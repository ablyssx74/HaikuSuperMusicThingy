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
#include <Window.h>

using namespace hsmt_desk;

namespace {

// messages the program already answers to (haiku-supermusicthingy.h)
const uint32 kMsgShuffle = 'shuf', kMsgStop = 'stop', kMsgPlay = 'play', kMsgPause = 'paus', kMsgFavorite = 'adfv',
	kMsgActivate = 'atry';
const uint32 kTick = 'dkTk', kMenuOpen = 'dkOp', kMenuRemove = 'dkRm';
const uint32 kShelfDelete = 'JAHA';	// what a BDragger's "Remove replicant" posts

enum { kPlayButton, kStopButton, kShuffleButton, kFavoriteButton, kButtons };

BRect ArtRect() { return BRect(8, 8, 8 + kArtSize - 1, 8 + kArtSize - 1); }
BRect ButtonRect(int i)
{
	float left = 120 + i * 48;
	return BRect(left, 56, left + 39, 85);
}
BRect VolumeRect() { return BRect(120, 94, kWidth - 16, 108); }

// there is no panel: everything sits on the wallpaper
const rgb_color kButton = {20, 20, 24, 110},
	kShadow = {0, 0, 0, 170},
	kText = {255, 255, 255, 255}, kDim = {222, 222, 228, 255}, kAccent = {224, 70, 130, 255};

}


class SMTDeskPlayer : public BView {
public:
	SMTDeskPlayer(BMessage* archive)
		: BView(archive)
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
		BView::DetachedFromWindow();
	}

	virtual void MessageReceived(BMessage* message)
	{
		switch (message->what) {
			case kTick:
				if (!BMessenger(HSMT_APP_SIGNATURE).IsValid())
					_NotRunning();
				else if (!fDraggingVolume)
					_Ask();
				break;
			case kState:
				_TakeState(message);
				break;
			case kMenuOpen:
				_Open();
				break;
			case kMenuRemove:
				Window()->PostMessage(kShelfDelete, this, NULL);
				break;
			default:
				BView::MessageReceived(message);
		}
	}

	virtual void Draw(BRect)
	{
		SetDrawingMode(B_OP_ALPHA);
		SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
		BRect art = ArtRect();
		if (fArt != NULL) {
			SetDrawingMode(B_OP_COPY);
			DrawBitmap(fArt, art.LeftTop());
			SetDrawingMode(B_OP_ALPHA);
		} else {
			SetHighColor(kButton);
			FillRect(art);
			SetHighColor(kDim);
			BPoint c(art.left + art.Width() / 2, art.top + art.Height() / 2);
			FillEllipse(c + BPoint(-10, 18), 12, 9);
			FillRect(BRect(c.x - 2, c.y - 28, c.x + 2, c.y + 18));
			FillRect(BRect(c.x - 2, c.y - 28, c.x + 24, c.y - 18));
		}

		BFont font(be_bold_font);
		font.SetSize(13);
		SetFont(&font);
		_Text(fRunning ? fStation : BString("SuperMusicThingy"), 26, kText);
		font = *be_plain_font;
		font.SetSize(11);
		SetFont(&font);
		_Text(fRunning ? fSong : BString("Press play to start it"), 44, kDim);

		for (int i = 0; i < kButtons; i++)
			_DrawButton(i);

		BRect v = VolumeRect();
		float y = v.top + v.Height() / 2, x = v.left + 6 + (v.Width() - 12) * fVolume / 100;
		SetHighColor(kButton);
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
	void _Text(const BString& text, float baseline, rgb_color color)
	{
		BString line(text);
		line.ReplaceAll("\n", " ");
		BFont font;
		GetFont(&font);
		font.TruncateString(&line, B_TRUNCATE_END, kWidth - 120 - 10);
		SetHighColor(kShadow);
		DrawString(line.String(), BPoint(121, baseline + 1));
		SetHighColor(color);
		DrawString(line.String(), BPoint(120, baseline));
	}

	void _DrawButton(int i)
	{
		BRect r = ButtonRect(i);
		SetHighColor(kButton);
		FillRoundRect(r, 7, 7);
		float x = r.left + 20, y = r.top + 15;
		bool lit = i == kFavoriteButton && fRunning && fFavorite;
		SetHighColor(lit ? kAccent : fRunning || i == kPlayButton ? kText : kDim);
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
			if (i == kPlayButton)
				be_roster->Launch(HSMT_APP_SIGNATURE);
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
		if (changed)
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

	BMessageRunner*	fRunner = NULL;
	BBitmap*		fArt = NULL;
	int64			fArtKey = 0;
	BString			fStation, fSong;
	bool			fRunning = false, fPlaying = false, fPaused = false, fFavorite = false;
	bool			fDraggingVolume = false, fMoving = false;
	int32			fVolume = 75;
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
