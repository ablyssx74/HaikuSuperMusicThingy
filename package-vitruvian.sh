#!/bin/sh
# Builds haikusupermusicthingy_<version>_amd64.deb (run make -f Makefile.vitruvian first, with the same PROJECTM).
# The folder it assembles the package in is left in /tmp.
set -e
cd "$(dirname "$0")"
: "${PROJECTM:=$HOME/projectm}"
ver=$(tr -d 'v \r\n' < VERSION).1-17
vos=$(dpkg-query -W -f='${Version}' vos)
data=/system/data/HaikuSuperMusicThingy
root=$(mktemp -d)
chmod 755 "$root"
mkdir -p "$root/DEBIAN" "$root/system/apps" "$root$data/milkdrops/presets_stock" "$root/system/lib/haikusupermusicthingy"
# the program must look for projectM in the package's own folder, whatever PROJECTM was when it was built (1.0.21.1-11
# shipped with the build folder as its search path, and did not start anywhere else: "Missing libraries: libprojectM-4.so.4")
case "$(readelf -d out-vitruvian/HaikuSuperMusicThingy | grep -E 'RUNPATH|RPATH')" in
*"[/system/lib/haikusupermusicthingy]"*) ;;
*) echo "the program's library search path is not /system/lib/haikusupermusicthingy; rebuild it with make -f Makefile.vitruvian" >&2; exit 1 ;;
esac
install -m 755 out-vitruvian/HaikuSuperMusicThingy "$root/system/apps/HaikuSuperMusicThingy"
install -m 755 out-vitruvian/SuperMusicTray.so "$root$data/SuperMusicTray.so"
install -m 755 out-vitruvian/SuperMusicReplicant.so "$root$data/SuperMusicReplicant.so"
cp -r presets_stock/. "$root$data/milkdrops/presets_stock/"
cp -P "$PROJECTM"/lib/libprojectM-4.so.4* "$root/system/lib/haikusupermusicthingy/"
cp lib/LICENSE.txt "$root$data/projectM-LICENSE.txt"
cat > "$root$data/projectM.txt" <<'END'
/system/lib/haikusupermusicthingy/libprojectM-4.so is projectM 4.1.8, unchanged, under the GNU LGPL 2.1.
Its sources: https://github.com/projectM-visualizer/projectm/releases/tag/v4.1.8
END
cat > "$root/DEBIAN/postinst" <<'END'
#!/bin/sh
# a .deb carries no file attributes, and icons and signatures are looked up in them: copied from the resources
resattr -O -o /system/apps/HaikuSuperMusicThingy /system/apps/HaikuSuperMusicThingy || true
mimeset -f /system/apps/HaikuSuperMusicThingy || true
END
chmod 755 "$root/DEBIAN/postinst"
# vos-bundle applies this setup recipe (data, not code) after the files are in. The add-ons need their signature too:
# Tracker finds the replicant's add-on by it
mkdir -p "$root/usr/share/vos/bundle-recipes"
cat > "$root/usr/share/vos/bundle-recipes/haikusupermusicthingy" <<END
# postinst of haikusupermusicthingy
resattr /system/apps/HaikuSuperMusicThingy $data/SuperMusicReplicant.so $data/SuperMusicTray.so
mimeset /system/apps/HaikuSuperMusicThingy $data/SuperMusicReplicant.so $data/SuperMusicTray.so
END
chmod 644 "$root/usr/share/vos/bundle-recipes/haikusupermusicthingy"
# the entry in the Deskbar's Applications menu
mkdir -p "$root/system/data/deskbar/menu/Applications"
ln -s /system/apps/HaikuSuperMusicThingy "$root/system/data/deskbar/menu/Applications/HaikuSuperMusicThingy"
cat > "$root/DEBIAN/control" <<EOC
Package: haikusupermusicthingy
Version: $ver
Architecture: amd64
Maintainer: ablyssx74 <noreply@users.noreply.github.com>
Depends: vos (>= 0.7.0+git250), vos (<< 0.8~), libmpv2, libsdl2-2.0-0, libopenal1, libgl1, libgl1-mesa-dri, libcurl4t64
Section: sound
Priority: optional
Description: HaikuSuperMusicThingy, a SomaFM player, for Vitruvian
 The Haiku player for SomaFM's stations, with its projectM visuals.
EOC
dpkg-deb --root-owner-group --build "$root" "haikusupermusicthingy_${ver}_amd64.deb"
