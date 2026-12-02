#!/bin/bash
# Builds the standalone mupage.exe from the files of this project (no IceTray needed).
set -e
cd "$(dirname "$0")"
CORE=../private/MUPAGE
g++ -std=c++17 -O2 -I../public -I$CORE -I. \
  -DGIT_VERSION='"test"' -DBUILD_DATE='"test"' \
  $CORE/{EventTime,Muons,OutputWriter,Parameters,Vector,Random,ParseArgs,Generator}.cc \
  OutputWriterNative.cc mupage.cc -o mupage.exe
echo "built standalone/mupage.exe"
