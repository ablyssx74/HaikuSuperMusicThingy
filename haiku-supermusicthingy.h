/*
 * Copyright 2026, ablyss supermusicthingy@epluribusunix.net
 * All rights reserved. Distributed under the terms of the MIT license.
 */
#ifndef SUPER_MUSIC_WINDOW_H
#define SUPER_MUSIC_WINDOW_H

#ifdef USE_PROJECTM
#include <projectM-4/projectM.h>
#endif



#include <Application.h>
#include <Window.h>
#include <StatusBar.h>
#include <StringView.h>
#include <Slider.h>
#include <Button.h>
#include <Application.h>
#include <LayoutBuilder.h>
#include <SupportDefs.h>
#include <InterfaceDefs.h>
#include <LayoutBuilder.h>
#include <TabView.h>    
#include <ListView.h>   
#include <OutlineListView.h>
#include <ScrollView.h> 
#include <TextView.h> 
#include <CheckBox.h>
#include <map>
#include <string>
#include <ListView.h>
#include <Bitmap.h>
#include <vector>
#include <set>
#include <Region.h>





struct Channel {
    std::string title;
    std::string id;
    std::string desc;
    std::string listeners;
    std::string largeimage;
    std::string image;
    std::string url; 
    std::string server;     // the name of the server it comes from (empty: SomaFM)
    std::set<std::string> supported_bitrates; 
    std::map<std::string, std::string> quality_map; 
};

class SongLabel; 
class SpectrumView;
class IconButton; 
class IconView;

enum {
	MSG_TOGGLE_SHOW_UPDATES = 'tshu',
	MSG_DEBUG   = 'debg',
    MSG_SHUFFLE = 'shuf',
    MSG_STOP    = 'stop',
    MSG_PLAY    = 'play',
    MSG_PAUSE   = 'paus',
    MSG_VOL_UP  = 'v_up',
    MSG_VOL_DN  = 'v_dn',
    MSG_FAVS    = 'favs',
    MSG_OPEN_URL = 'burl',
    MSG_VOL_CHANGE = 'vchg',
    MSG_UPDATE_BITRATE = 'bitr',
	MSG_PRESET_SELECTED   = 'prsl',
	MSG_REFRESH_PRESETS   = 'prrf',
	MSG_TOGGLE_FULLSCREEN = 'tgfs',
    MSG_UPDATE_SONG = 'updt', 
    MSG_UPDATE_ART = 'dart',    
    MSG_ADD_FAV     = 'adfv', 
    MSG_DEL_FAV     = 'dlfv',
    MSG_PLAY_FAV    = 'plfv',
    MSG_ART_STATE      = 'artv',
    MSG_PLAY_LAST      = 'pLst',
    MSG_SERVER_ADD     = 'sadd',
    MSG_SERVER_EDIT    = 'sedt',
    MSG_SERVER_REMOVE  = 'srem',
    MSG_SERVER_DATA    = 'sdat',
    MSG_SERVER_EDIT_DONE = 'sedn',
    MSG_CFG_AUTO_SHUFFLE = 'c_as',
    MSG_CFG_ICON_SIZE = 'i_sz',
    MSG_TOGGLE_PRESETS = 'e_cv',
    MSG_CFG_AUTO_PresetTimer = 'c_pt',
    MSG_CFG_VSYNC = 'c_vs',
    MSG_CFG_LOOPBACK = 'c_lb',
    MSG_CFG_NOTIFY       = 'c_nt',
    MSG_CFG_QUALITY      = 'c_qu',
    MSG_CFG_THEME        = 'c_th',
    MSG_PLAY_STATION     = 'plst', 
    MSG_TOGGLE_VISUALS   = 'tvis',
    MSG_EQ_CHANGED = 'eqch',
    MSG_TOGGLE_EQ  = 'eqtg',
	MSG_AUDIO_READY = 'AudR',
	MSG_UPDATE_BOUNCE = 'bnce',
	MSG_TOGGLE_LADSPA = 'tlad',	
	MSG_SET_PRESET_ROCK = 'prsr',
	MSG_SET_PRESET_BASS = 'prsb',	
	MSG_SET_PRESET_JAZZ = 'prsj',	
	MSG_SET_PRESET_FLAT = 'prsf',	
	MSG_CFG_SYS_TRAY = 'stry',	
	MSG_VOL_STEP_REQUEST = 'sdlv',
	MSG_ACTIVATE_APP = 'atry',
	MSG_TAB_SELECTED = 'tbsl',      // a tab was chosen (compact mode: size the window to it)
	// the tray icon's tool tip: it asks what is playing, and is answered with "text"
	MSG_NOW_PLAYING_ASK = 'npAs',
	MSG_NOW_PLAYING = 'npTx',
	MSG_OPEN_SETTINGS = 'mtse',
	MSG_COMPACTM_CHANGED = 'cmod',
	MSG_COVER_SIZE = 'cvsz',        // the Cover size slider, let go
	MSG_COVER_SIZE_LIVE = 'cvsl',   // ... while it moves
	MSG_SLEEP_TIMER_TICK = 'slpt',
    MSG_SLEEP_CHANGED    = 'slpc',
    MSG_SHUFFLE_STATIONS_TICK    = 'sstt',
    MSG_SHUFFLE_STATIONS_CHANGED = 'sstc',
    MSG_TOGGLE_Spectrum  = 'tsmb',
    MSG_SHUFFLE_FAVS_CHANGED = 'sfch',
    MSG_HIDE_VISUALS_REQUEST = 'tvps',
    MSG_VISUALS_FIRST_FRAME = 'tvff',
    MSG_VOL_CHANGED= 'bvci',
    MSG_MUTE_TOGGLED = 'mute',
    MSG_SHOW_TITLE = 'msct',
    MSG_SHOW_DESC = 'mscd',
    MSG_CFG_DEBUG = 'dbug',
    MSG_DISABLE_REPLICA = 'drep',
    MODE_BARS = 0,
    MODE_LINE_WAVE,
    MODE_LONG_WAVE, 
    MODE_PONG_BALLS, 
    MODE_RAINDROPS, 
    MODE_REPLICA,
    MODE_ACID_MELT,
    MODE_MOTO_RIDER,
    MODE_WERE_OPEN_NEON_SIGN,
    MODE_COUNT
};




// A tab view that tells its window when a tab is chosen.
class SMTTabView : public BTabView {
public:
	SMTTabView(const char* name) : BTabView(name) {}
	void Select(int32 index) override {
		BTabView::Select(index);
		if (Window()) Window()->PostMessage(MSG_TAB_SELECTED);
	}
};

class SuperMusicWindow : public BWindow {
public:
    SuperMusicWindow();
    
    virtual 	 ~SuperMusicWindow();     
    virtual 	 void MessageReceived(BMessage* message);
    void 		 UpdateStatus(const char* station, const char* song);
    void 		 RefreshFavorites();
    void 		 UpdateFavButtons(); 
    void 		 SendNotification(const char* songTitle); 
    void 		 ApplyTheme(); 
    virtual 	 void Show();
    void 		 StartVisuals();
    void 		 StopVisuals();
    void 		 ReallyStopVisuals();
    virtual 	 bool QuitRequested();
#ifdef SMT_TRACE
    virtual 	 void FrameResized(float width, float height);
#endif
    void 		 PlayStation(const Channel& chan);
    void 		 PopulateStationList(); 
    void 		 RebuildExternalServers();
    void 		 StartServerLoad(int32 index);
    void 		 ShowServerDialog(int32 index);
    int32 		 SelectedServerIndex(bool* isServerRow);
    void 		 DownloadStationIcons(); 
    bool 		 shuffleFavsOnly;    
    BBitmap*     fAlbumArt;
    BView*       fArtView;
    std::map<std::string, BBitmap*> fArtCache; 
    void 		 UpdateMPVFilters(); 	
    void 		 ApplyPreset(const float* values); 
	void 		 UpdateTrayState(bool enabled, bool hideWindow = true);
	void 	  	 ResizeWindowToFit();
	void      	 DoDownloadLoop(); 
	bool 		 IsFullscreenActive() const { return fFullscreenActive; }
	thread_id 	 VisualsThreadID() const { return fVisualsThreadID; }
	
	  
private:
	bool fIsStartingUp;
	BString fOverrideTabTarget = "";
	thread_id fVisualsThreadID;

	bool fFullscreenActive = false; 
	BGroupView* fNormalControlsWrapper;
	BGroupView* fCompactControlsWrapper;
	BGroupView* fCompactSpectrumWrapper;
    BGroupView* fRightSideControlGroup;
  	thread_id fDownloadThreadID; // Tracks the running download worker loop thread
    bool      fIsQuitting;    

	bigtime_t fPrevFrameTime = 0;
	BGroupView* fMetaAndSpectrumStack = nullptr; 
	BTab* fRadioTab = nullptr; 
    BTab* fStationTab = nullptr; 
    BTab* fFavTab = nullptr; 
    BTab* fConfigTab = nullptr; 
    BTab* fAboutTab = nullptr; 

    BStringView*    fSleepLabel;
    BMenuField*     fSleepField;
    BPopUpMenu*     fSleepMenu;
    BMessageRunner* fSleepRunner;

    BStringView*    fShuffleStationsLabel;
    BMenuField*     fShuffleStationsField;
    BPopUpMenu*     fShuffleStationsMenu;
    BMessageRunner* fShuffleStationsRunner;

    
    IconButton* fPlayBtn;
    IconButton* fStopBtn;
    IconButton* fPauseBtn;
    BGroupView* fPlayerGroup;   

    
    BGroupView* fRadioGroup;
    BGroupView* fStationGroup;
    BGroupView* fFavGroup;
    BGroupView* fConfigGroup;
    BGroupView* fAboutGroup;
    BGroupView* fControlsGroup;
    BGroupView* fControlStack;
    
    BCheckBox*  fChkDebug;
    BCheckBox*  fChkNotify;
    BMenuField* fSizeField;
    BPopUpMenu* fSizeMenu;
    
    BPopUpMenu* fQualityMenu;
    BMenuField* fQualityField;
    BStringView* fQualityLabel;
    
	BStringView* fSizeLabel;
	
    IconView* fConfigLogo;
    
    BCheckBox* fChkShuffle;
    BCheckBox* fEnableSpectrum;
    BCheckBox* fChkSysTray;
    BCheckBox* fChkTheme;
    BCheckBox* fShowUpdateCheck;
    BCheckBox* fChkSong;
    BCheckBox* fChkTitle;
    BCheckBox* fChkPresetTimer;
    BCheckBox* fChkVsync;
    BCheckBox* fChkLoopback;
    
	BMenuField* fPresetField; 
    BTabView*     fTabView;
    BListView*    fFavList;    
    BListView*    fPresetList;
    BScrollView*  fPresetScroll;
    BCheckBox*    fPresetToggle;  
    BGroupView*   fSizeContainer; 
    BCheckBox*    chkShuffle; 
    BCheckBox* 	  chksysTray;
    BButton*      fBtnAddFav;
    BButton*      fBtnDelFav;
    BStringView*  fStationView;
    BStringView*  fListenersView;
    BStringView*  fquality; 
    BTextView*    fSongView;
    BString       NowPlayingText();
    BControl* 	  fVolumeSlider; 
    BButton*      fShuffleBtn;
    BButton* 	  fApplyEQBtn;
    BCheckBox*    fVisualsCheckbox; 
    BCheckBox*    fShuffleFavsCheckbox; 
    BCheckBox*    fCompactModeRadio;  
    BCheckBox*    fCompactModeConfig;
    BSlider*      fCoverSlider;
    void _SyncCompactCheckboxes(bool value);
    BOutlineListView* fStationList; 
    BButton*      fAddServerBtn;
    bool          fNoArt = false;      // a station is playing that has no picture: the cover is left out
    bool          fArtHidden = false;
    SongLabel*    fDescView;
    void 		  UpdateUI(); 
	BSlider* 	  fEQSliders[15];
    BSlider 	 *fLimitInput, *fLimitLimit, *fLimitRelease;
    BCheckBox* 	  fEQToggle;
    BCheckBox* 	  fEnableladspa;
    BGroupView*   fEQContainer;
    SpectrumView* fSpectrum;
    std::map<std::string, BBitmap*> fIconCache;

   
    #ifdef USE_PROJECTM
    projectm_handle fProjectM; 
	#else
    void*          fProjectM; 
	#endif 
};




#endif
