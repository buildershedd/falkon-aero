#!/bin/bash
# Build the single file installer. Run as root in a fresh Arch Linux container,
# from the top of the source tree. The result is written to dist/.
set -euo pipefail

LIBAEROQT_REF=7de22e712f52
SARIBBON_REF=v2.9.0

# The falkon package brings in every library the browser links against
pacman -Syu --noconfirm --needed falkon base-devel git cmake ninja extra-cmake-modules \
    qt6-tools qt6-svg kwidgetsaddons kwindowsystem kconfig kcompletion kcoreaddons \
    kio frameworkintegration ki18n python

src=$PWD
work=$(mktemp -d)
deps=$work/deps
stage=$work/stage
version=$(sed -n 's/^set(FALKON_AERO_VERSION "\(.*\)")$/\1/p' CMakeLists.txt)

git clone -q https://gitgud.io/atmk/libaero-qt "$work/libaero-qt"
git -C "$work/libaero-qt" checkout -q "$LIBAEROQT_REF"
git clone -q --depth 1 --branch "$SARIBBON_REF" https://github.com/czyt1988/SARibbon "$work/SARibbon"

for lib in libaero-qt SARibbon; do
    cmake -S "$work/$lib" -B "$work/build-$lib" -G Ninja -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_INSTALL_PREFIX="$deps" -DCMAKE_INSTALL_LIBDIR=lib
    cmake --build "$work/build-$lib"
    cmake --install "$work/build-$lib"
done

cmake -S "$src" -B "$work/build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF \
    -DBUILD_PYTHON_SUPPORT=OFF -DCMAKE_PREFIX_PATH="$deps" \
    -DCMAKE_INSTALL_PREFIX="$stage" -DCMAKE_INSTALL_LIBDIR=lib
cmake --build "$work/build"
cmake --install "$work/build"

# Libraries that no Arch repository has travel with the browser
cp -a "$deps"/lib/libAeroQt*.so* "$deps"/lib/libSARibbonBar*.so* "$stage/lib/"
rm -rf "$stage/include"

cmake -S "$src/installer" -B "$work/setup" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build "$work/setup"

mkdir -p "$src/dist"
out=$src/dist/falkon-aero-setup-$version-x86_64.run
python3 "$src/installer/pack.py" "$work/setup/falkon-aero-setup" "$stage" "$version" "$out"

# The packed file has to install and the installed browser has to start
QT_QPA_PLATFORM=offscreen HOME=$work/home "$out" --silent --prefix "$work/home/app"
QT_QPA_PLATFORM=offscreen HOME=$work/home "$work/home/app/falkon-aero" --version
