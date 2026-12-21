// SuperMusicThingy's mini player for the desktop: a replicant that is only a remote control for the program. It runs
// inside Tracker, so it does nothing but draw and send messages: no audio, no network, no image decoding.
#include "hsmt_desk.h"

#include <Bitmap.h>
#include <Dragger.h>
#include <File.h>
#include <MenuItem.h>
#include <MessageRunner.h>
#include <Messenger.h>
#include <PopUpMenu.h>
#include <Roster.h>
#include <String.h>
#include <View.h>
#include <InterfaceDefs.h>
#include <Node.h>
#include <Screen.h>
#include <TranslationUtils.h>
#include <Window.h>
#include <fs_attr.h>

#include <dlfcn.h>
#include <math.h>
#include <string.h>
#include <sys/stat.h>
#include <typeinfo>
#include <vector>

using namespace hsmt_desk;

namespace {

// messages the program already answers to (haiku-supermusicthingy.h)
const uint32 kMsgShuffle = 'shuf', kMsgStop = 'stop', kMsgPlay = 'play', kMsgPause = 'paus', kMsgFavorite = 'adfv',
	kMsgActivate = 'atry';
const uint32 kFrame = 'dkFr', kTick = 'dkTk', kMenuOpen = 'dkOp', kMenuQuit = 'dkQt', kMenuRemove = 'dkRm';
const uint32 kShelfDelete = 'JAHA';	// what a BDragger's "Remove replicant" posts

enum { kPlayButton, kStopButton, kShuffleButton, kFavoriteButton, kButtons };

BRect ArtRect() { return BRect(8, 8, 8 + kArtSize - 1, 8 + kArtSize - 1); }
BRect ButtonRect(int i)
{
	float left = 120 + i * 48;
	return BRect(left, 56, left + 39, 85);
}
BRect VolumeRect() { return BRect(120, 94, kWidth - 16, 108); }

// there is no panel: everything sits on the wallpaper, so there are colors for a dark one and for a light one
struct Colors {
	rgb_color button, shadow, text, dim;
};
const Colors kOnDark = {{20, 20, 24, 110}, {0, 0, 0, 170}, {255, 255, 255, 255}, {222, 222, 228, 255}};
const Colors kOnLight = {{255, 255, 255, 120}, {255, 255, 255, 170}, {18, 18, 22, 255}, {48, 48, 56, 255}};
const rgb_color kAccent = {224, 70, 130, 255};

// SnakeTracker's own answer to "is the wallpaper light here?", which it colors the icon labels by
typedef bool (*WallpaperLightUnder)(BWindow*, BRect, bool*);

// Any other Tracker: the same question, answered from the wallpaper it is set to show (the attribute on the Desktop folder).
class Wallpaper {
public:
	Wallpaper() : fChanged(0), fMode(kTiled), fWidth(0), fHeight(0), fColumns(0) {}

	bool LightUnder(BView* desktop, BRect area)
	{
		_Refresh();
		const int32 plain = BScreen().DesktopColor().Brightness();
		if (fGrid.empty())
			return plain > 140;

		// where the picture sits in the view (as BackgroundImage::Show() places it)
		const BRect view = desktop->Bounds();
		const float viewWidth = view.Width() + 1, viewHeight = view.Height() + 1;
		float scale = 1, left = fOffset.x, top = fOffset.y;
		if (fMode == kScaled)
			scale = max_c(viewWidth / fWidth, viewHeight / fHeight);
		if (fMode != kAtOffset) {
			left = (viewWidth - fWidth * scale) / 2;
			top = (viewHeight - fHeight * scale) / 2;
		}

		int32 sum = 0;
		const int kAcross = 16, kDown = 8;
		for (int j = 0; j < kDown; j++) {
			for (int i = 0; i < kAcross; i++) {
				float x = (area.left + (i + 0.5f) * area.Width() / kAcross - left) / scale;
				float y = (area.top + (j + 0.5f) * area.Height() / kDown - top) / scale;
				int32 px = (int32)floorf(x), py = (int32)floorf(y);
				if (fMode == kTiled) {
					px = (px % fWidth + fWidth) % fWidth;
					py = (py % fHeight + fHeight) % fHeight;
				} else if (px < 0 || py < 0 || px >= fWidth || py >= fHeight) {
					sum += plain;
					continue;
				}
				sum += fGrid[(py / kSquare) * fColumns + px / kSquare];
			}
		}
		return sum / (kAcross * kDown) > 140;
	}

private:
	enum { kAtOffset, kCentered, kScaled, kTiled };
	static const int32 kSquare = 8;

	void _Refresh()
	{
		BString path;
		int32 mode = kTiled;
		BPoint offset;
		_Setting(path, mode, offset);
		fMode = mode;
		fOffset = offset;

		struct stat st;
		time_t changed = path.Length() > 0 && stat(path.String(), &st) == 0 ? st.st_mtime : 0;
		if (path == fPath && changed == fChanged)
			return;
		fPath = path;
		fChanged = changed;
		fGrid.clear();
		if (path.Length() == 0)
			return;

		// the picture is loaded once, and only how bright it is is kept
		BBitmap* picture = BTranslationUtils::GetBitmap(path.String());
		if (picture == NULL)
			return;
		if (picture->ColorSpace() == B_RGB32 || picture->ColorSpace() == B_RGBA32) {
			fWidth = picture->Bounds().IntegerWidth() + 1;
			fHeight = picture->Bounds().IntegerHeight() + 1;
			fColumns = (fWidth + kSquare - 1) / kSquare;
			fGrid.assign(fColumns * ((fHeight + kSquare - 1) / kSquare), 0);
			for (int32 top = 0; top < fHeight; top += kSquare) {
				for (int32 left = 0; left < fWidth; left += kSquare) {
					int32 sum = 0, count = 0;
					for (int32 y = top; y < top + kSquare && y < fHeight; y += 2) {
						const uint8* line = (const uint8*)picture->Bits() + y * picture->BytesPerRow();
						for (int32 x = left; x < left + kSquare && x < fWidth; x += 2, count++) {
							rgb_color color = {line[x * 4 + 2], line[x * 4 + 1], line[x * 4], 255};
							sum += color.Brightness();
						}
					}
					fGrid[(top / kSquare) * fColumns + left / kSquare] = sum / count;
				}
			}
		}
		delete picture;
	}

	// the picture for the workspace shown: one set for it alone, or else the last one that includes it
	void _Setting(BString& path, int32& mode, BPoint& offset)
	{
		BPath desktop;
		if (find_directory(B_DESKTOP_DIRECTORY, &desktop) != B_OK)
			return;
		BNode node(desktop.Path());
		attr_info info;
		if (node.InitCheck() != B_OK || node.GetAttrInfo("be:bgndimginfo", &info) != B_OK
			|| info.size <= 0 || info.size > 1024 * 1024)
			return;
		std::vector<char> buffer(info.size);
		BMessage settings;
		if (node.ReadAttr("be:bgndimginfo", info.type, 0, &buffer[0], info.size) != info.size
			|| settings.Unflatten(&buffer[0]) != B_OK)
			return;

		const uint32 mask = 1u << current_workspace();
		const char* each;
		for (int32 i = 0; settings.FindString("be:bgndimginfopath", i, &each) == B_OK; i++) {
			uint32 workspaces = (uint32)settings.GetInt32("be:bgndimginfoworkspaces", i, -1);
			if ((workspaces & mask) == 0)
				continue;
			path = each;
			mode = settings.GetInt32("be:bgndimginfomode", i, kTiled);
			offset = BPoint();
			settings.FindPoint("be:bgndimginfooffset", i, &offset);
			if (workspaces == mask)
				break;
		}
	}

	BString				fPath;
	time_t				fChanged;
	int32				fMode, fWidth, fHeight, fColumns;
	BPoint				fOffset;
	std::vector<uint8>	fGrid;
};

}


class SMTDeskPlayer : public BView {
public:
	SMTDeskPlayer(BMessage* archive)
		: BView(archive), fColors(&kOnDark), fRunner(NULL), fRunnerFast(NULL), fHaveBars(false), fHaveColors(false), fArt(NULL), fArtKey(0),
		fRunning(false), fPlaying(false), fPaused(false), fFavorite(false), fDraggingVolume(false), fMoving(false), fVolume(75)
	{
		SetFlags(Flags() | B_WILL_DRAW | B_TRANSPARENT_BACKGROUND);
		ResizeTo(kWidth - 1, kHeight - 1);
		if (FindView("_dragger_") == NULL) {
			AddChild(new BDragger(BRect(kWidth - 9, kHeight - 9, kWidth - 2, kHeight - 2), this,
				B_FOLLOW_RIGHT | B_FOLLOW_BOTTOM));
		}
	}

	virtual ~SMTDeskPlayer()
	{
		delete fRunner;
		delete fRunnerFast;
		delete fArt;
	}

	static _EXPORT BArchivable* Instantiate(BMessage* archive);

	virtual status_t Archive(BMessage* archive, bool deep) const
	{
		status_t status = BView::Archive(archive, deep);
		if (status != B_OK)
			return status;
		archive->RemoveName("class");
		archive->AddString("class", HSMT_DESK_CLASS);
		archive->RemoveName("add_on");
		return archive->AddString("add_on", HSMT_DESK_SIGNATURE);
	}

	virtual void AttachedToWindow()
	{
		BView::AttachedToWindow();
		SetViewColor(B_TRANSPARENT_COLOR);
		SetLowColor(B_TRANSPARENT_COLOR);
		BMessage tick(kTick);
		delete fRunner;
		fRunner = new BMessageRunner(BMessenger(this), &tick, 1000000);
		_Ask();
	}

	virtual void DetachedFromWindow()
	{
		delete fRunner;
		fRunner = NULL;
		delete fRunnerFast;
		fRunnerFast = NULL;
		BView::DetachedFromWindow();
	}

	virtual void MessageReceived(BMessage* message)
	{
		switch (message->what) {
			case kTick:
				if (_LookAtWallpaper())
					Invalidate();
				if (!BMessenger(HSMT_APP_SIGNATURE).IsValid())
					_NotRunning();
				else if (!fDraggingVolume)
					_Ask();
				break;
			case kFrame:
				// the spectrum moves: asked for often, only while it is shown
				if (fHaveBars && !fDraggingVolume && BMessenger(HSMT_APP_SIGNATURE).IsValid())
					_Ask();
				break;
			case kState:
				_TakeState(message);
				break;
			case kMenuOpen:
				_Open();
				break;
			case kMenuQuit:
			{
				// really quits it (the music stops); the Play button starts it again, without a window
				BMessenger app(HSMT_APP_SIGNATURE);
				if (app.IsValid()) {
					BMessage quit(B_QUIT_REQUESTED);
					app.SendMessage(&quit, (BHandler*)NULL, 0);
				}
				break;
			}
			case kMenuRemove:
				Window()->PostMessage(kShelfDelete, this, NULL);
				break;
			default:
				BView::MessageReceived(message);
		}
	}

	virtual void Draw(BRect)
	{
		// (a new wallpaper has the Desktop draw again, so the colors change with it)
		if (_LookAtWallpaper())
			Invalidate();
		SetDrawingMode(B_OP_ALPHA);
		SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
		BRect art = ArtRect();
		if (fArt != NULL) {
			SetDrawingMode(B_OP_COPY);
			DrawBitmap(fArt, art.LeftTop());
			SetDrawingMode(B_OP_ALPHA);
		} else if (fHaveBars) {
			// no cover, a station playing: the spectrum in its place
			SetHighColor(fColors->button);
			FillRect(art);
			for (int i = 0; i < kBarCount; i++) {
				if (fHaveColors)
					SetHighColor(fBarColors[i * 3], fBarColors[i * 3 + 1], fBarColors[i * 3 + 2]);
				else
					SetHighColor(kAccent);
				float h = 2 + fBars[i] * (art.Height() - 4) / 255.0f;
				float left = art.left + 1 + i * 4;
				FillRect(BRect(left, art.bottom - 1 - h, left + 2, art.bottom - 1));
			}
		} else {
			SetHighColor(fColors->button);
			FillRect(art);
			SetHighColor(fColors->dim);
			BPoint c(art.left + art.Width() / 2, art.top + art.Height() / 2);
			FillEllipse(c + BPoint(-10, 18), 12, 9);
			FillRect(BRect(c.x - 2, c.y - 28, c.x + 2, c.y + 18));
			FillRect(BRect(c.x - 2, c.y - 28, c.x + 24, c.y - 18));
		}

		BFont font(be_bold_font);
		font.SetSize(13);
		SetFont(&font);
		_Text(fRunning ? fStation : BString("SuperMusicThingy"), 26, fColors->text);
		font = *be_plain_font;
		font.SetSize(11);
		SetFont(&font);
		_Text(fRunning ? fSong : BString("Press play to start it"), 44, fColors->dim);

		for (int i = 0; i < kButtons; i++)
			_DrawButton(i);

		BRect v = VolumeRect();
		float y = v.top + v.Height() / 2, x = v.left + 6 + (v.Width() - 12) * fVolume / 100;
		SetHighColor(fColors->button);
		FillRoundRect(BRect(v.left, y - 2, v.right, y + 2), 2, 2);
		if (fRunning) {
			SetHighColor(kAccent);
			FillRoundRect(BRect(v.left, y - 2, x, y + 2), 2, 2);
			FillEllipse(BPoint(x, y), 6, 6);
		}
	}

	virtual void MouseDown(BPoint where)
	{
		BMessage* message = Window()->CurrentMessage();
		int32 buttons = message->GetInt32("buttons", B_PRIMARY_MOUSE_BUTTON);
		if (buttons & B_SECONDARY_MOUSE_BUTTON) {
			BPopUpMenu* menu = new BPopUpMenu("desk_player", false, false);
			menu->AddItem(new BMenuItem("Open SuperMusicThingy", new BMessage(kMenuOpen)));
			BMenuItem* quit = new BMenuItem("Quit SuperMusicThingy", new BMessage(kMenuQuit));
			quit->SetEnabled(BMessenger(HSMT_APP_SIGNATURE).IsValid());
			menu->AddItem(quit);
			menu->AddSeparatorItem();
			menu->AddItem(new BMenuItem("Remove from desktop", new BMessage(kMenuRemove)));
			menu->SetTargetForItems(this);
			menu->SetAsyncAutoDestruct(true);
			menu->Go(ConvertToScreen(where), true, false, true);
			return;
		}

		for (int i = 0; i < kButtons; i++) {
			if (ButtonRect(i).Contains(where)) {
				_Press(i);
				return;
			}
		}
		if (fRunning && VolumeRect().InsetByCopy(-4, -4).Contains(where)) {
			fDraggingVolume = true;
			SetMouseEventMask(B_POINTER_EVENTS, B_LOCK_WINDOW_FOCUS);
			_VolumeTo(where.x, false);
			return;
		}
		if (ArtRect().Contains(where) && message->GetInt32("clicks", 1) == 2) {
			_Open();
			return;
		}
		// anywhere else: the player is moved about
		fMoving = true;
		fGrab = where;
		SetMouseEventMask(B_POINTER_EVENTS, B_LOCK_WINDOW_FOCUS);
	}

	virtual void MouseMoved(BPoint where, uint32, const BMessage*)
	{
		if (fDraggingVolume)
			_VolumeTo(where.x, false);
		else if (fMoving && Parent() != NULL) {
			BPoint to = Frame().LeftTop() + (where - fGrab);
			BRect room = Parent()->Bounds();
			to.x = max_c(room.left, min_c(to.x, room.right - Bounds().Width()));
			to.y = max_c(room.top, min_c(to.y, room.bottom - Bounds().Height()));
			MoveTo(to);
			if (_LookAtWallpaper())
				Invalidate();
		}
	}

	virtual void MouseUp(BPoint where)
	{
		if (fDraggingVolume)
			_VolumeTo(where.x, true);
		fDraggingVolume = false;
		fMoving = false;
	}

private:
	// true when the colors had to change
	bool _LookAtWallpaper()
	{
		if (Window() == NULL || Parent() == NULL)
			return false;
#if __GNUC__ == 2
		// (32-bit Haiku: Tracker is a gcc2 program, with gcc2's names)
		const char* symbol = "WallpaperLightUnder__Q28BPrivate11BDeskWindowG5BRectPb";
		const char* desktopClass = "Q28BPrivate11BDeskWindow";
#else
		const char* symbol = "_ZN8BPrivate11BDeskWindow19WallpaperLightUnderE5BRectPb";
		const char* desktopClass = "N8BPrivate11BDeskWindowE";
#endif
		static WallpaperLightUnder ask = (WallpaperLightUnder)dlsym(RTLD_DEFAULT, symbol);
		bool light = false;
		BRect area(Frame().left + 120, Frame().top + 12, Frame().right - 10, Frame().bottom - 6);
		if (ask == NULL || strcmp(typeid(*Window()).name(), desktopClass) != 0
			|| !ask(Window(), area, &light)) {
			light = fWallpaper.LightUnder(Parent(), area);
		}
		const Colors* colors = light ? &kOnLight : &kOnDark;
		if (colors == fColors)
			return false;
		fColors = colors;
		return true;
	}

	void _Text(const BString& text, float baseline, rgb_color color)
	{
		BString line(text);
		line.ReplaceAll("\n", " ");
		BFont font;
		GetFont(&font);
		font.TruncateString(&line, B_TRUNCATE_END, kWidth - 120 - 10);
		SetHighColor(fColors->shadow);
		DrawString(line.String(), BPoint(121, baseline + 1));
		SetHighColor(color);
		DrawString(line.String(), BPoint(120, baseline));
	}

	void _DrawButton(int i)
	{
		BRect r = ButtonRect(i);
		SetHighColor(fColors->button);
		FillRoundRect(r, 7, 7);
		float x = r.left + 20, y = r.top + 15;
		bool lit = i == kFavoriteButton && fRunning && fFavorite;
		SetHighColor(lit ? kAccent : fRunning || i == kPlayButton ? fColors->text : fColors->dim);
		switch (i) {
			case kPlayButton:
				if (fRunning && fPlaying && !fPaused) {
					FillRect(BRect(x - 6, y - 8, x - 2, y + 8));
					FillRect(BRect(x + 2, y - 8, x + 6, y + 8));
				} else
					FillTriangle(BPoint(x - 6, y - 9), BPoint(x - 6, y + 9), BPoint(x + 9, y));
				break;
			case kStopButton:
				FillRect(BRect(x - 7, y - 7, x + 7, y + 7));
				break;
			case kShuffleButton:
				SetPenSize(2);
				StrokeLine(BPoint(x - 10, y - 6), BPoint(x - 4, y - 6));
				StrokeLine(BPoint(x - 4, y - 6), BPoint(x + 4, y + 6));
				StrokeLine(BPoint(x + 4, y + 6), BPoint(x + 7, y + 6));
				StrokeLine(BPoint(x - 10, y + 6), BPoint(x - 4, y + 6));
				StrokeLine(BPoint(x - 4, y + 6), BPoint(x + 4, y - 6));
				StrokeLine(BPoint(x + 4, y - 6), BPoint(x + 7, y - 6));
				SetPenSize(1);
				FillTriangle(BPoint(x + 6, y - 10), BPoint(x + 6, y - 2), BPoint(x + 12, y - 6));
				FillTriangle(BPoint(x + 6, y + 2), BPoint(x + 6, y + 10), BPoint(x + 12, y + 6));
				break;
			case kFavoriteButton:
				FillEllipse(BPoint(x - 4.5, y - 3), 5.5, 5.5);
				FillEllipse(BPoint(x + 4.5, y - 3), 5.5, 5.5);
				FillTriangle(BPoint(x - 9.3, y - 0.5), BPoint(x + 9.3, y - 0.5), BPoint(x, y + 10));
				break;
		}
	}

	void _Press(int i)
	{
		BMessenger app(HSMT_APP_SIGNATURE);
		if (!app.IsValid()) {
			if (i == kPlayButton) {
				// not running: it starts without a window and plays the last station (or a favorite)
				const char* args[] = { "--background", "--play" };
				be_roster->Launch(HSMT_APP_SIGNATURE, 2, (char**)args);
			}
			return;
		}
		uint32 what = kMsgStop;
		if (i == kPlayButton)
			what = fPlaying ? kMsgPause : kMsgPlay;
		else if (i == kShuffleButton)
			what = kMsgShuffle;
		else if (i == kFavoriteButton)
			what = kMsgFavorite;
		BMessage command(what);
		app.SendMessage(&command, (BHandler*)NULL, 0);	// (never waits: this is Tracker's desktop)
		_Ask();
	}

	void _Open()
	{
		BMessenger app(HSMT_APP_SIGNATURE);
		if (!app.IsValid()) {
			be_roster->Launch(HSMT_APP_SIGNATURE);
			return;
		}
		BMessage show(kMsgActivate);
		show.AddString("target_tab", "radio");
		app.SendMessage(&show, (BHandler*)NULL, 0);
	}

	void _Ask()
	{
		BMessenger app(HSMT_APP_SIGNATURE);
		if (!app.IsValid())
			return;
		BMessage ask(kAsk);
		ask.AddInt64("art", fArtKey);
		app.SendMessage(&ask, this, 0);
	}

	void _VolumeTo(float x, bool done)
	{
		BRect v = VolumeRect();
		int32 value = (int32)((x - v.left - 6) * 100 / (v.Width() - 12) + 0.5);
		value = max_c(0, min_c(value, 100));
		if (value == fVolume && !done)
			return;
		fVolume = value;
		BMessage set(kVolume);
		set.AddInt32("volume", value);
		set.AddBool("done", done);
		BMessenger(HSMT_APP_SIGNATURE).SendMessage(&set, (BHandler*)NULL, 0);
		Invalidate(v.InsetByCopy(-8, -8));
	}

	void _NotRunning()
	{
		if (!fRunning && fArt == NULL)
			return;
		fRunning = fPlaying = fPaused = fFavorite = false;
		fHaveBars = false;
		delete fRunnerFast;
		fRunnerFast = NULL;
		delete fArt;
		fArt = NULL;
		fArtKey = 0;
		Invalidate();
	}

	void _TakeState(BMessage* message)
	{
		BString station = message->GetString("station", ""), song = message->GetString("song", "");
		bool playing = message->GetBool("playing", false), paused = message->GetBool("paused", false),
			favorite = message->GetBool("favorite", false);
		int32 volume = fDraggingVolume ? fVolume : message->GetInt32("volume", fVolume);
		int64 art = message->GetInt64("art", 0);

		bool changed = !fRunning || station != fStation || song != fSong || playing != fPlaying || paused != fPaused
			|| favorite != fFavorite || volume != fVolume || art != fArtKey;
		if (art != fArtKey) {
			delete fArt;
			fArt = art != 0 ? _LoadArt() : NULL;
			fArtKey = art;
		}
		fRunning = true;
		fStation = station;
		fSong = song;
		fPlaying = playing;
		fPaused = paused;
		fFavorite = favorite;
		fVolume = volume;
		const void* bars = NULL;
		ssize_t barBytes = 0;
		bool haveBars = message->FindData("bars", B_RAW_TYPE, &bars, &barBytes) == B_OK && barBytes == kBarCount;
		if (haveBars) {
			memcpy(fBars, bars, kBarCount);
			const void* colors = NULL;
			ssize_t colorBytes = 0;
			fHaveColors = message->FindData("colors", B_RAW_TYPE, &colors, &colorBytes) == B_OK
				&& colorBytes == kBarCount * 3;
			if (fHaveColors)
				memcpy(fBarColors, colors, kBarCount * 3);
			if (fRunnerFast == NULL) {
				BMessage frame(kFrame);
				fRunnerFast = new BMessageRunner(BMessenger(this), &frame, 80000);
			}
		} else if (fRunnerFast != NULL) {
			delete fRunnerFast;
			fRunnerFast = NULL;
		}
		if (haveBars != fHaveBars)
			changed = true;
		fHaveBars = haveBars;
		if (changed || haveBars)
			Invalidate();
	}

	BBitmap* _LoadArt()
	{
		BPath path;
		if (!ArtPath(path))
			return NULL;
		BFile file(path.Path(), B_READ_ONLY);
		off_t size = 0;
		const size_t bytes = kArtSize * kArtSize * 4;
		if (file.InitCheck() != B_OK || file.GetSize(&size) != B_OK || size != (off_t)bytes)
			return NULL;
		BBitmap* bitmap = new BBitmap(BRect(0, 0, kArtSize - 1, kArtSize - 1), B_RGB32);
		if (bitmap->InitCheck() != B_OK || bitmap->BitsLength() < (int32)bytes
			|| file.Read(bitmap->Bits(), bytes) != (ssize_t)bytes) {
			delete bitmap;
			return NULL;
		}
		return bitmap;
	}

	const Colors*	fColors;
	Wallpaper		fWallpaper;
	BMessageRunner*	fRunner;
	BMessageRunner*	fRunnerFast;	// the spectrum's frames, while it is shown
	bool			fHaveBars, fHaveColors;
	uint8			fBarColors[kBarCount * 3];
	uint8			fBars[kBarCount];
	BBitmap*		fArt;
	int64			fArtKey;
	BString			fStation, fSong;
	bool			fRunning, fPlaying, fPaused, fFavorite;
	bool			fDraggingVolume, fMoving;
	int32			fVolume;
	BPoint			fGrab;
};


// (outside the class on purpose: defined inside, it is inline and this library would not export it)
BArchivable*
SMTDeskPlayer::Instantiate(BMessage* archive)
{
	if (!validate_instantiation(archive, HSMT_DESK_CLASS))
		return NULL;
	return new SMTDeskPlayer(archive);
}
