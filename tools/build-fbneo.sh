#!/usr/bin/env bash
# StereoStation - builds a subset of FinalBurn Neo (the arcade emulator, its own non-commercial licence: see its
# src/license.txt) and its libretro core for the PS5 as one static archive, packed the way tools/build-mesen.sh packs
# Mesen. The subset is cores/fbneo/Makefile.stereo's: the three stereoscopic arcade games' drivers and what they use.
# SPDX-License-Identifier: GPL-3.0-or-later
#
#   tools/build-fbneo.sh   -> build/fbneo-ps5/libfbneo.a
#
# Sources:
#   FBNEO_SOURCE  a checkout of FinalBurn Neo's libretro repository (default third_party/fbneo), e.g.
#                 git clone https://github.com/libretro/FBNeo third_party/fbneo
#                 Built with StereoStation's changes (cores/fbneo/patches: each frame's eye from the games' shutter
#                 glasses line, their 3D switches on by default) made to a copy, plus cores/fbneo/Makefile.stereo and
#                 cores/fbneo/stereo_stubs.cpp. Its generated headers (the driver list of this subset, the 68000's
#                 opcode tables) are made on the PC with perl and the PC's compiler, as its Makefile makes them.
#
# The archive is self-contained: every object is linked into one relocatable object, every symbol but the libretro
# API (and StereoStation's retro_glasses_frame_eye) is made local, and those are renamed fb_retro_*.
#
# FBNEO_COMPILER: a host clang++ instead of the PS5 one, to try the build and the packing on a PC.

set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
fb=${FBNEO_SOURCE:-$root/third_party/fbneo}
out="$root/build/fbneo-ps5"
[[ -z ${FBNEO_COMPILER:-} ]] || out="$root/build/fbneo-host" # a PC build kept apart from the PS5 one
jobs=${BUILD_JOBS:-$(nproc 2>/dev/null || echo 4)}

[[ -f $fb/src/burner/libretro/Makefile && -f $fb/src/burn/drv/sega/d_turbo.cpp ]] || {
    echo "FinalBurn Neo source missing in $fb: clone it there (git clone https://github.com/libretro/FBNeo third_party/fbneo) or set FBNEO_SOURCE" >&2
    exit 2
}
command -v perl >/dev/null || { echo "FinalBurn Neo's generated headers need perl" >&2; exit 2; }
host_cc=$(command -v cc || command -v gcc || command -v clang) || { echo "FinalBurn Neo's 68000 tables need a PC C compiler" >&2; exit 2; }
host_cxx=$(command -v c++ || command -v g++ || command -v clang++) || { echo "FinalBurn Neo's generated headers need a PC C++ compiler" >&2; exit 2; }
version=$(git -C "$fb" describe --tags --always 2>/dev/null || echo unknown)

# A copy of the source with StereoStation's changes, its generated headers made
src="$out/src"
patches=("$root"/cores/fbneo/patches/*.patch)
patch_sum=$(cat "${patches[@]}" "$root/cores/fbneo/Makefile.stereo" "$root/cores/fbneo/stereo_stubs.cpp" | sha256sum | cut -c1-16)
lr="$src/src/burner/libretro"
if [[ ! -f $src/.copied || $(cat "$src/.copied") != "$version $patch_sum" ]]; then
    rm -rf "$src"
    mkdir -p "$src"
    (cd "$fb" && tar --exclude=.git --exclude='*.o' --exclude='*.a' --exclude='*.so' -cf - src) | tar -xf - -C "$src"
    for p in "${patches[@]}"; do # some of its drivers have CRLF line ends: --binary keeps them
        patch -s --binary -p1 -d "$src" <"$p" || { echo "$(basename "$p") doesn't apply to this FinalBurn Neo ($version)" >&2; exit 1; }
    done
    cp "$root/cores/fbneo/Makefile.stereo" "$root/cores/fbneo/stereo_stubs.cpp" "$lr/"
    echo "==> [fbneo] generating its headers"
    rm -rf "$src/src/dep/generated"
    make -s -C "$lr" SUBSET=stereo CC_SYSTEM="$host_cc" CXX_SYSTEM="$host_cxx" generate-files >"$out/generate.log" 2>&1 ||
        { cat "$out/generate.log" >&2; echo "generating FinalBurn Neo's headers failed" >&2; exit 1; }
    rm -f "$lr"/m68kmake "$lr"/ctvmake "$lr"/pgmspritecreate
    grep -q 'subroc3d' "$src/src/dep/generated/driverlist.h" || { echo "FinalBurn Neo's driver list has no SubRoc-3D" >&2; exit 1; }
    echo "$version $patch_sum" >"$src/.copied"
fi

# What Makefile.stereo compiles, and how (its paths are relative to the libretro directory)
printed() { make -s -C "$lr" SUBSET=stereo "$1" | tr ' ' '\n' | awk 'NF'; }
mapfile -t sources < <(printed stereo-sources | sed "s#^\.\./\.\./#$src/src/#")
mapfile -t includes < <(printed stereo-includes | sed "s#^\.\./\.\./#-I$src/src/#")
mapfile -t defines < <(printed stereo-defines)
(( ${#sources[@]} > 100 )) || { echo "couldn't read the source list from Makefile.stereo" >&2; exit 1; }
for s in "${sources[@]}"; do
    [[ -f $s ]] || { echo "Makefile.stereo lists $s, which isn't there" >&2; exit 1; }
done

if [[ -z ${FBNEO_COMPILER:-} ]]; then
    sdk="${PS5_PAYLOAD_SDK:-$root/.deps/native/ps5-payload-sdk}"
    [[ -d $sdk ]] || bash "$root/tools/setup-native-dependencies.sh" >/dev/null
    export PS5_PAYLOAD_SDK=$sdk USE_CCACHE=0
    cc=(sh "$root/tooling/prospero-clang18")
else
    cc=("$FBNEO_COMPILER")
fi
llvm=$(dirname "$(command -v llvm-ar-18 || command -v llvm-ar)")
ar="$llvm/llvm-ar-18"; [[ -x $ar ]] || ar="$llvm/llvm-ar"
objcopy="$llvm/llvm-objcopy-18"; [[ -x $objcopy ]] || objcopy="$llvm/llvm-objcopy"
nm="$llvm/llvm-nm-18"; [[ -x $nm ]] || nm="$llvm/llvm-nm"
lld=$(command -v ld.lld-18 || command -v ld.lld)

# Its libretro Makefile's flags for a PC (C++98, -ffast-math with -frounding-math), less gcc's own, for the PS5's CPU
cpu=(-march=znver2 -mtune=znver2)
[[ -z ${FBNEO_COMPILER:-} ]] || cpu=()
common=("${cpu[@]}" -O3 -DNDEBUG -ffast-math -frounding-math -fomit-frame-pointer -fPIC -ffunction-sections -fdata-sections
    -w "${defines[@]}" "-DGIT_VERSION=\"$version\"" "${includes[@]}")
mkdir -p "$out/obj"
stamp="$version $patch_sum $(printf '%s ' "${common[@]}" "${cc[@]}" | sha256sum | cut -c1-16)"
if [[ ! -f $out/obj/.stamp || $(cat "$out/obj/.stamp") != "$stamp" ]]; then
    rm -rf "$out/obj"
    mkdir -p "$out/obj"
    echo "$stamp" >"$out/obj/.stamp"
fi

echo "==> [fbneo] building $version (${#sources[@]} files, $jobs jobs)"
compile() {
    local s=$1 obj=$2
    if [[ $s == *.cpp ]]; then
        "${cc[@]}" -x c++ "${common[@]}" -std=gnu++98 -c "$s" -o "$obj"
    else
        "${cc[@]}" -x c "${common[@]}" -std=gnu99 -c "$s" -o "$obj"
    fi
}
objects=()
pids=()
for s in "${sources[@]}"; do
    rel=${s#"$src/src/"}
    obj="$out/obj/${rel//\//_}.o"
    objects+=("$obj")
    if [[ ! -f $obj || $s -nt $obj ]]; then
        compile "$s" "$obj" &
        pids+=($!)
        if (( ${#pids[@]} >= jobs )); then
            wait "${pids[0]}" || { echo "compiling FinalBurn Neo failed" >&2; exit 1; }
            pids=("${pids[@]:1}")
        fi
    fi
done
for pid in "${pids[@]}"; do
    wait "$pid" || { echo "compiling FinalBurn Neo failed" >&2; exit 1; }
done

echo "==> [fbneo] isolating its symbols"
work="$out/isolate"
rm -rf "$work"
mkdir -p "$work"
"$lld" -r -o "$work/fbneo.o" "${objects[@]}"
"$nm" --defined-only --extern-only "$work/fbneo.o" | awk '{print $NF}' | grep -E '^retro_' | sort -u >"$work/api.txt"
grep -q '^retro_run$' "$work/api.txt" || { echo "no retro_* symbols in FinalBurn Neo's libretro core" >&2; exit 1; }
grep -q '^retro_glasses_frame_eye$' "$work/api.txt" || { echo "FinalBurn Neo's archive has no retro_glasses_frame_eye: the patches?" >&2; exit 1; }
sed 's/.*/& fb_&/' "$work/api.txt" >"$work/rename.txt"
"$objcopy" --keep-global-symbols="$work/api.txt" "$work/fbneo.o" "$work/fbneo-local.o"
"$objcopy" --redefine-syms="$work/rename.txt" "$work/fbneo-local.o" "$work/fbneo-ps5.o"
rm -f "$out/libfbneo.a"
"$ar" rcs "$out/libfbneo.a" "$work/fbneo-ps5.o"
echo "==> [fbneo] $(grep -c '^retro_' "$work/api.txt") libretro functions as fb_retro_*"
echo "==> [fbneo] $out/libfbneo.a"
