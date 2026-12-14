# HaikuSuperMusicThingy on Vitruvian

The Haiku player, built with `HSMT_VITRUVIAN`, projectM visuals included.

    make -f Makefile.vitruvian PROJECTM=<projectM 4 install folder>
    PROJECTM=<the same> ./package-vitruvian.sh

Debian only has projectM 3, so projectM 4.1.8 is built from its sources and put into the package. The package installs only
on the `vos` version it was built on.

- Vitruvian's SDL cannot open a window, so the visualizer draws offscreen and `vitruvian/hsmt_vos.h` shows the frames in a
  BWindow. The visuals listen to the speaker output through PipeWire.
- Vitruvian's `BListView` does not see double clicks (event times and `system_time()` differ), so the station lists use the
  events' click count.
- The built-in update check is off: Ablyss Package Manager does the updating.
