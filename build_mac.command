#!/bin/bash
# 在 Mac 上建置並安裝到本資料夾的 dist/（需要 Command Line Tools 與 cmake）
set -e
cd "$(dirname "$0")"
# 有些 Mac 的 Command Line Tools 留有殘缺的舊 C++ 標頭目錄，會蓋過 SDK 內完整的標頭；此時改用 SDK 的
CLT_CXX="$(xcode-select -p)/usr/include/c++/v1"
SDK_CXX="$(xcrun --show-sdk-path)/usr/include/c++/v1"
if [ -d "$CLT_CXX" ] && [ ! -e "$CLT_CXX/algorithm" ] && [ -e "$SDK_CXX/algorithm" ]; then
  export CPLUS_INCLUDE_PATH="$SDK_CXX" OBJCPLUS_INCLUDE_PATH="$SDK_CXX"
fi
cmake -B build -DCMAKE_BUILD_TYPE=Release "$@"
cmake --build build --parallel 6 --target Brit800 OmniDrive engine_test reverb_test demo drive_test
mkdir -p dist
for N in "Brit800:Brit 800" "OmniDrive:Omni Drive"; do
  APP="$(find "build/${N%%:*}_artefacts" -name "${N##*:}.app" -maxdepth 3 | head -1)"
  ditto "$APP" "dist/${N##*:}.app"
  codesign --force --deep -s - "dist/${N##*:}.app"
  echo "完成：$(pwd)/dist/${N##*:}.app"
done
