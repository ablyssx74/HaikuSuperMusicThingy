// HaikuSuperMusicThingy on Vitruvian. Its SDL has no video driver for app_server, so the visualizer's SDL window is kept
// offscreen (it holds the OpenGL context) and each frame is read back into a BWindow. The window's input is handed to the
// visualizer as the SDL events it already handles. Included after <SDL2/SDL.h> and the OpenAL headers.
#pragma once

#include <Application.h>
#include <Bitmap.h>
#include <Screen.h>
#include <View.h>
#include <Window.h>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <mutex>
#include <string>
#include <vector>

#define HSMT_DATA_DIR "/system/data/HaikuSuperMusicThingy"
#define HSMT_LADSPA_DIR "/usr/lib/ladspa"   // (unused: the LADSPA option is not offered here)

namespace hsmt_vos {

inline std::mutex gEventLock, gWindowLock;
inline std::deque<SDL_Event> gEvents;
inline std::atomic<int> gWidth{800}, gHeight{600};
inline std::atomic<bool> gShown{false}, gFullscreen{false};

inline void Push(const SDL_Event& event)
{
	std::lock_guard<std::mutex> lock(gEventLock);
	gEvents.push_back(event);
}

inline void PushWindowEvent(Uint8 what, int a = 0, int b = 0)
{
	SDL_Event e = {};
	e.type = SDL_WINDOWEVENT;
	e.window.event = what;
	e.window.data1 = a;
	e.window.data2 = b;
	Push(e);
}

class VisualView : public BView {
public:
	VisualView(BRect frame) : BView(frame, "visuals", B_FOLLOW_ALL, B_WILL_DRAW | B_FRAME_EVENTS)
	{
		SetViewColor(B_TRANSPARENT_COLOR);
	}
	void AttachedToWindow() override { MakeFocus(true); }
	void FrameResized(float width, float height) override
	{
		gWidth = (int)width + 1;
		gHeight = (int)height + 1;
		PushWindowEvent(SDL_WINDOWEVENT_SIZE_CHANGED, gWidth, gHeight);
	}
	void KeyDown(const char* bytes, int32 count) override
	{
		if (count < 1 || bytes[0] != B_ESCAPE)
			return;
		SDL_Event e = {};
		e.type = SDL_KEYDOWN;
		e.key.keysym.sym = SDLK_ESCAPE;
		Push(e);
	}
	void MouseDown(BPoint) override
	{
		BMessage* message = Window()->CurrentMessage();
		int32 buttons = message->GetInt32("buttons", 0);
		SDL_Event e = {};
		e.type = SDL_MOUSEBUTTONDOWN;
		e.button.button = (buttons & B_SECONDARY_MOUSE_BUTTON) ? SDL_BUTTON_RIGHT
			: (buttons & B_TERTIARY_MOUSE_BUTTON) ? SDL_BUTTON_MIDDLE : SDL_BUTTON_LEFT;
		e.button.clicks = message->GetInt32("clicks", 1);
		Push(e);
	}
	void MessageReceived(BMessage* message) override
	{
		if (message->what != B_MOUSE_WHEEL_CHANGED) {
			BView::MessageReceived(message);
			return;
		}
		float delta = message->GetFloat("be:wheel_delta_y", 0);
		if (delta == 0)
			return;
		SDL_Event e = {};
		e.type = SDL_MOUSEWHEEL;
		e.wheel.y = delta < 0 ? 1 : -1;
		Push(e);
	}
};

class VisualWindow : public BWindow {
public:
	VisualWindow(BRect frame, const char* title) : BWindow(frame, title, B_TITLED_WINDOW, 0)
	{
		view = new VisualView(Bounds());
		AddChild(view);
	}
	bool QuitRequested() override
	{
		PushWindowEvent(SDL_WINDOWEVENT_CLOSE);   // the visualizer hides the window
		return false;
	}
	VisualView* view;
	BRect restore;
};

inline VisualWindow* gWindow = nullptr;
inline BBitmap* gBitmap = nullptr;

inline int Init(Uint32 flags)
{
	setenv("SDL_VIDEODRIVER", "offscreen", 1);
	SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
	return SDL_Init(flags);
}

inline SDL_Window* CreateWindow(const char* title, int, int, int w, int h, Uint32 flags)
{
	BRect screen = BScreen().Frame();
	// (the offscreen buffer cannot be resized, so it is as large as the screen and only the window's part of it is drawn)
	SDL_Window* sdl = SDL_CreateWindow(title, 0, 0, (int)screen.Width() + 1, (int)screen.Height() + 1, flags);
	if (sdl == nullptr)
		return nullptr;
	std::lock_guard<std::mutex> lock(gWindowLock);
	float left = (int)((screen.Width() - w) / 2), top = (int)((screen.Height() - h) / 2);
	gWindow = new VisualWindow(BRect(left, top, left + w - 1, top + h - 1), title);
	gWidth = w;
	gHeight = h;
	gWindow->Show();
	gShown = true;
	return sdl;
}

inline void ShowWindow(SDL_Window*)
{
	std::lock_guard<std::mutex> lock(gWindowLock);
	if (gWindow != nullptr && gWindow->Lock()) {
		if (gWindow->IsHidden())
			gWindow->Show();
		gWindow->Activate();
		gShown = true;
		gWindow->Unlock();
	}
}

inline void HideWindow(SDL_Window*)
{
	std::lock_guard<std::mutex> lock(gWindowLock);
	if (gWindow != nullptr && gWindow->Lock()) {
		if (!gWindow->IsHidden())
			gWindow->Hide();
		gShown = false;
		gWindow->Unlock();
	}
}

inline void DestroyWindow(SDL_Window* sdl)
{
	{
		std::lock_guard<std::mutex> lock(gWindowLock);
		if (gWindow != nullptr && gWindow->Lock())
			gWindow->Quit();
		gWindow = nullptr;
		gShown = false;
		delete gBitmap;
		gBitmap = nullptr;
	}
	SDL_DestroyWindow(sdl);
}

inline Uint32 GetWindowFlags(SDL_Window*)
{
	return (gShown ? SDL_WINDOW_SHOWN : 0) | (gFullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
}

inline void GetWindowSize(SDL_Window*, int* w, int* h)
{
	*w = gWidth;
	*h = gHeight;
}

inline int SetWindowFullscreen(SDL_Window*, Uint32 flags)
{
	std::lock_guard<std::mutex> lock(gWindowLock);
	if (gWindow == nullptr || !gWindow->Lock())
		return -1;
	BRect target;
	if (flags != 0 && !gFullscreen) {
		gWindow->restore = gWindow->Frame();
		target = BScreen(gWindow).Frame();
		gWindow->SetLook(B_NO_BORDER_WINDOW_LOOK);
		gWindow->SetFeel(B_FLOATING_ALL_WINDOW_FEEL);
		gFullscreen = true;
	} else if (flags == 0 && gFullscreen) {
		target = gWindow->restore;
		gWindow->SetFeel(B_NORMAL_WINDOW_FEEL);
		gWindow->SetLook(B_TITLED_WINDOW_LOOK);
		gFullscreen = false;
	}
	if (target.IsValid()) {
		gWindow->MoveTo(target.LeftTop());
		gWindow->ResizeTo(target.Width(), target.Height());
		gWidth = (int)target.Width() + 1;    // (the caller asks for the size at once)
		gHeight = (int)target.Height() + 1;
		gWindow->Activate();
		gWindow->view->MakeFocus(true);
	}
	gWindow->Unlock();
	return 0;
}

inline int ShowCursor(int toggle)
{
	if (toggle == SDL_DISABLE)
		be_app->HideCursor();
	else
		be_app->ShowCursor();
	return toggle;
}

inline void SwapWindow(SDL_Window*)
{
	static std::vector<uint8_t> pixels;
	const int w = gWidth, h = gHeight;
	pixels.resize((size_t)w * h * 4);
	// projectM puts the frame in framebuffer 0 but leaves one of its own buffers bound for reading
	typedef void (*BindFramebuffer)(unsigned int, unsigned int);
	static BindFramebuffer bindFramebuffer = (BindFramebuffer)SDL_GL_GetProcAddress("glBindFramebuffer");
	if (bindFramebuffer != nullptr)
		bindFramebuffer(0x8CA8 /* GL_READ_FRAMEBUFFER */, 0);
	glReadPixels(0, 0, w, h, GL_BGRA, GL_UNSIGNED_BYTE, pixels.data());

	std::lock_guard<std::mutex> lock(gWindowLock);
	if (gWindow == nullptr)
		return;
	if (gBitmap == nullptr || (int)gBitmap->Bounds().Width() + 1 != w || (int)gBitmap->Bounds().Height() + 1 != h) {
		delete gBitmap;
		gBitmap = new BBitmap(BRect(0, 0, w - 1, h - 1), B_RGB32);
	}
	// OpenGL's rows run bottom up
	for (int y = 0; y < h; y++) {
		memcpy((uint8_t*)gBitmap->Bits() + (size_t)y * gBitmap->BytesPerRow(), &pixels[(size_t)(h - 1 - y) * w * 4],
			(size_t)w * 4);
	}
	if (gWindow->LockWithTimeout(100000) == B_OK) {
		gWindow->view->DrawBitmap(gBitmap);
		gWindow->view->Sync();
		gWindow->Unlock();
	}
}

inline int PollEvent(SDL_Event* event)
{
	// SDL's own events concern the offscreen buffer only: drop them
	SDL_PumpEvents();
	SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);
	std::lock_guard<std::mutex> lock(gEventLock);
	if (gEvents.empty())
		return 0;
	*event = gEvents.front();
	gEvents.pop_front();
	return 1;
}

// The visuals listen to what the speakers play: PipeWire's "monitor" of the output, when the user wants that and it is
// there; otherwise the default input.
inline ALCdevice* CaptureOpen(const ALCchar* name, ALCuint frequency, ALCenum format, ALCsizei size, bool loopback)
{
	std::string monitor;
	if (name == nullptr && loopback) {
		const ALCchar* list = alcGetString(nullptr, ALC_CAPTURE_DEVICE_SPECIFIER);
		for (; list != nullptr && *list != '\0'; list += strlen(list) + 1) {
			if (strstr(list, "Monitor") != nullptr) {
				monitor = list;
				break;
			}
		}
		if (!monitor.empty())
			name = monitor.c_str();
	}
	return alcCaptureOpenDevice(name, frequency, format, size);
}

}   // namespace hsmt_vos

#define SDL_Init                  hsmt_vos::Init
#define SDL_CreateWindow          hsmt_vos::CreateWindow
#define SDL_ShowWindow            hsmt_vos::ShowWindow
#define SDL_HideWindow            hsmt_vos::HideWindow
#define SDL_DestroyWindow         hsmt_vos::DestroyWindow
#define SDL_GetWindowFlags        hsmt_vos::GetWindowFlags
#define SDL_GetWindowSize         hsmt_vos::GetWindowSize
#define SDL_SetWindowFullscreen   hsmt_vos::SetWindowFullscreen
#define SDL_ShowCursor            hsmt_vos::ShowCursor
#define SDL_GL_SwapWindow         hsmt_vos::SwapWindow
#define SDL_PollEvent             hsmt_vos::PollEvent
#define alcCaptureOpenDevice(n, f, fmt, s) hsmt_vos::CaptureOpen((n), (f), (fmt), (s), cfg.autoLoopbackInput)
