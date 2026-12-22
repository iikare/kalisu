#!/bin/zsh

# cross-compile script
echo
read -q "sdl?cross compile SDL3? (y/n) "
echo
read -q "mupdf?cross compile mupdf? (y/n) "
echo

if [[ $sdl =~ ^[Yy]$ ]]
then
  sdldir=./dpd/SDL
  sdlout=./dpd/SDL-win
  sdlbuild=./build/SDL3
  rm -rf $sdlout $sdlbuild
  cmake -S $sdldir -B $sdlbuild -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE=build-scripts/cmake-toolchain-mingw64-x86_64.cmake \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=${sdlout:a} \
    -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST_LIBRARY=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF
  cmake --build $sdlbuild -j $(nproc)
  cmake --install $sdlbuild
  rm -rf $sdlbuild
fi

if [[ $mupdf =~ ^[Yy]$ ]]
then
  mupdfdir=./dpd/mupdf/
  cd "$mupdfdir"

  export CC=x86_64-w64-mingw32-gcc
  export CXX=x86_64-w64-mingw32-g++
  export AR=x86_64-w64-mingw32-ar
  export LD=x86_64-w64-mingw32-ld
  export RANLIB=x86_64-w64-mingw32-ranlib

  make OS=win64 CROSSCOMPILE=x86_64-w64-mingw32- clean
  
  make OS=win64 CROSSCOMPILE=x86_64-w64-mingw32- generate
  
  make -j$(nproc) \
    OS=win64 \
    CROSSCOMPILE=x86_64-w64-mingw32- \
    HAVE_X11=no \
    HAVE_GLUT=no \
    HAVE_CURL=no \
    HAVE_GUMBO=no \
    HAVE_TESSERACT=no \
    HAVE_LEPTONICA=no \
    XCFLAGS="-msse4.1" \
    libs
fi
