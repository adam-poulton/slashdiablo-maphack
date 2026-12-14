#ifdef BH_AGENT

#include "FrameCapture.h"

#include <gl/GL.h>

#include <atomic>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <vector>

#include "FrameRecorder.h"
#include "ImportRedirect.h"

#pragma comment(lib, "opengl32.lib")

namespace Agent {
namespace FrameCapture {

namespace {

// Past OpenGL 1.1, which is all the Windows header declares.
constexpr GLenum kReadFramebuffer = 0x8CA8;
constexpr GLenum kReadFramebufferBinding = 0x8CAA;
constexpr GLenum kPixelPackBuffer = 0x88EB;
constexpr GLenum kPixelPackBufferBinding = 0x88ED;
typedef void (APIENTRY* BindFramebuffer)(GLenum target, GLuint framebuffer);
typedef void (APIENTRY* BindBuffer)(GLenum target, GLuint buffer);

constexpr int kBytesPerPixel = 4;
constexpr int kFramesToSkip = 1;
constexpr int kMaxUnreadErrors = 16;

struct Pending {
	std::string path;
	std::function<void(const CapturedFrame&)> done;
	int framesToSkip;
};

typedef BOOL (WINAPI* SwapBuffersFunction)(HDC);
SwapBuffersFunction swapBuffers = nullptr;
typedef BOOL (WINAPI* StretchBltFunction)(HDC, int, int, int, int, HDC, int, int, int, int, DWORD);
StretchBltFunction stretchBlt = nullptr;
std::atomic<bool> presenting(false);
std::atomic<const char*> presenter(nullptr);
std::mutex pendingLock;
std::vector<Pending> pending;

// The window's whole client area from the back buffer of the context current
// on this thread, bottom row first, as OpenGL keeps it. Every piece of state
// the read depends on is the renderer's, so each is set for the read and put
// back after it.
bool ReadBackBuffer(HDC dc, std::vector<unsigned char>& pixels, CapturedFrame& frame) {
	RECT client = {};
	if (!GetClientRect(WindowFromDC(dc), &client) || client.right <= 0 || client.bottom <= 0) {
		frame.error = "the game window has no client area to read";
		return false;
	}
	auto bindFramebuffer = (BindFramebuffer)wglGetProcAddress("glBindFramebuffer");
	auto bindBuffer = (BindBuffer)wglGetProcAddress("glBindBuffer");
	if (!bindFramebuffer || !bindBuffer) {
		frame.error = "the renderer's OpenGL has no framebuffer objects";
		return false;
	}
	frame.width = client.right;
	frame.height = client.bottom;
	pixels.resize((size_t)frame.width * frame.height * kBytesPerPixel);

	GLint framebuffer = 0, packBuffer = 0, readBuffer = 0, rowLength = 0, skipRows = 0, skipPixels = 0;
	glGetIntegerv(kReadFramebufferBinding, &framebuffer);
	glGetIntegerv(kPixelPackBufferBinding, &packBuffer);
	glGetIntegerv(GL_PACK_ROW_LENGTH, &rowLength);
	glGetIntegerv(GL_PACK_SKIP_ROWS, &skipRows);
	glGetIntegerv(GL_PACK_SKIP_PIXELS, &skipPixels);
	bindFramebuffer(kReadFramebuffer, 0);
	bindBuffer(kPixelPackBuffer, 0);
	glGetIntegerv(GL_READ_BUFFER, &readBuffer);
	glReadBuffer(GL_BACK);
	glPixelStorei(GL_PACK_ROW_LENGTH, 0);
	glPixelStorei(GL_PACK_SKIP_ROWS, 0);
	glPixelStorei(GL_PACK_SKIP_PIXELS, 0);

	// An error the renderer left unread would be taken for the read's own.
	for (int unread = 0; unread < kMaxUnreadErrors && glGetError() != GL_NO_ERROR; unread++) {}
	glReadPixels(0, 0, frame.width, frame.height, GL_BGRA_EXT, GL_UNSIGNED_BYTE, pixels.data());
	bool read = glGetError() == GL_NO_ERROR;

	glPixelStorei(GL_PACK_ROW_LENGTH, rowLength);
	glPixelStorei(GL_PACK_SKIP_ROWS, skipRows);
	glPixelStorei(GL_PACK_SKIP_PIXELS, skipPixels);
	glReadBuffer((GLenum)readBuffer);
	bindBuffer(kPixelPackBuffer, (GLuint)packBuffer);
	bindFramebuffer(kReadFramebuffer, (GLuint)framebuffer);
	if (!read)
		frame.error = "OpenGL refused the read of the back buffer";
	return read;
}

CapturedFrame Capture(HDC dc, const std::string& path) {
	CapturedFrame frame;
	std::vector<unsigned char> pixels;
	if (!ReadBackBuffer(dc, pixels, frame))
		return frame;
	FILE* file = nullptr;
	if (fopen_s(&file, path.c_str(), "wb") != 0 || !file) {
		frame.error = "cannot write the frame to " + path;
		return frame;
	}
	size_t rowBytes = (size_t)frame.width * kBytesPerPixel;
	bool written = true;
	for (int row = frame.height - 1; row >= 0 && written; row--)
		written = fwrite(pixels.data() + row * rowBytes, 1, rowBytes, file) == rowBytes;
	if (fclose(file) != 0 || !written)
		frame.error = "cannot write the frame to " + path;
	return frame;
}

// The back buffer as top-down BGRA, for the recorder, which notes a frame it
// could not be read for without its pixels.
void Record(HDC dc, double ms) {
	CapturedFrame frame;
	std::vector<unsigned char> pixels;
	if (!ReadBackBuffer(dc, pixels, frame)) {
		FrameRecorder::Presented(ms, frame.width, frame.height, {});
		return;
	}
	size_t rowBytes = (size_t)frame.width * kBytesPerPixel;
	std::vector<unsigned char> rows(pixels.size());
	for (int row = 0; row < frame.height; row++)
		memcpy(rows.data() + row * rowBytes, pixels.data() + (frame.height - 1 - row) * rowBytes, rowBytes);
	FrameRecorder::Presented(ms, frame.width, frame.height, std::move(rows));
}

BOOL WINAPI CapturingSwapBuffers(HDC dc) {
	presenting = true;
	presenter = "d2gl";
	if (FrameRecorder::Recording())
		Record(dc, FrameRecorder::Now());
	std::vector<Pending> due;
	{
		std::lock_guard<std::mutex> lock(pendingLock);
		for (auto request = pending.begin(); request != pending.end();) {
			if (request->framesToSkip-- > 0) {
				++request;
				continue;
			}
			due.push_back(std::move(*request));
			request = pending.erase(request);
		}
	}
	for (const Pending& request : due)
		request.done(Capture(dc, request.path));
	return swapBuffers(dc);
}

// What the window was given, read from the same source into a 32-bit DIB the
// same size, in the window's stretch mode: GDI turns the game's 8-bit colours
// into the palette's as it does for the window.
bool ReadGdiFrame(HDC window, HDC source, int sx, int sy, int sw, int sh, int width, int height,
		std::vector<unsigned char>& pixels) {
	BITMAPINFO info = {};
	info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	info.bmiHeader.biWidth = width;
	info.bmiHeader.biHeight = -height;
	info.bmiHeader.biPlanes = 1;
	info.bmiHeader.biBitCount = 32;
	info.bmiHeader.biCompression = BI_RGB;
	void* bits = nullptr;
	HDC memory = CreateCompatibleDC(source);
	HBITMAP bitmap = memory ? CreateDIBSection(memory, &info, DIB_RGB_COLORS, &bits, NULL, 0) : NULL;
	bool read = false;
	if (bitmap && bits) {
		HGDIOBJ previous = SelectObject(memory, bitmap);
		SetStretchBltMode(memory, GetStretchBltMode(window));
		read = stretchBlt(memory, 0, 0, width, height, source, sx, sy, sw, sh, SRCCOPY) != 0;
		GdiFlush();
		if (read) {
			const unsigned char* from = (const unsigned char*)bits;
			pixels.assign(from, from + (size_t)width * height * kBytesPerPixel);
		}
		SelectObject(memory, previous);
	}
	if (bitmap)
		DeleteObject(bitmap);
	if (memory)
		DeleteDC(memory);
	return read;
}

// D2Gdi presents a frame with one StretchBlt, from the 8-bit DIB section the
// game drew it in to the window (D2Gdi.dll 1.13c, at 0x6BDA), and calls
// StretchBlt for nothing else.
BOOL WINAPI PresentingStretchBlt(HDC dest, int x, int y, int width, int height, HDC source, int sx, int sy,
		int sw, int sh, DWORD rop) {
	presenter = "gdi";
	bool wanted = FrameRecorder::Recording();
	double ms = wanted ? FrameRecorder::Now() : 0;
	BOOL drawn = stretchBlt(dest, x, y, width, height, source, sx, sy, sw, sh, rop);
	if (wanted && drawn) {
		std::vector<unsigned char> pixels;
		if (width <= 0 || height <= 0 || !ReadGdiFrame(dest, source, sx, sy, sw, sh, width, height, pixels))
			pixels.clear();
		FrameRecorder::Presented(ms, width, height, std::move(pixels));
	}
	return drawn;
}

}  // namespace

bool Install(HMODULE renderer) {
	swapBuffers = (SwapBuffersFunction)GetProcAddress(GetModuleHandleA("gdi32.dll"), "SwapBuffers");
	return swapBuffers && RedirectImport(renderer, "gdi32.dll", "SwapBuffers", (void*)CapturingSwapBuffers) > 0;
}

bool InstallGdi(HMODULE renderer) {
	stretchBlt = (StretchBltFunction)GetProcAddress(GetModuleHandleA("gdi32.dll"), "StretchBlt");
	return stretchBlt && RedirectImport(renderer, "gdi32.dll", "StretchBlt", (void*)PresentingStretchBlt) > 0;
}

const char* Presenter() {
	return presenter;
}

bool Presenting() {
	return presenting;
}

void Request(const std::string& path, std::function<void(const CapturedFrame&)> done) {
	std::lock_guard<std::mutex> lock(pendingLock);
	pending.push_back({path, std::move(done), kFramesToSkip});
}

}  // namespace FrameCapture
}  // namespace Agent

#endif
