#!/usr/bin/env bash
set -e
cd /usr/src/tdesktop/Telegram
./configure.sh \
    -D CMAKE_CONFIGURATION_TYPES=Debug \
    -D CMAKE_C_FLAGS_DEBUG="-O0" \
    -D CMAKE_CXX_FLAGS_DEBUG="-O0" \
    -D TDESKTOP_API_TEST=ON
cd ../out
ninja="$(sed -n 's/^CMAKE_MAKE_PROGRAM:[A-Z]*=//p' CMakeCache.txt)"
objects="$("$ninja" -f build-Debug.ninja -t targets all | sed 's/: [^:]*$//' \
    | grep -E 'SourceFiles/(boxes/background_box|boxes/background_preview_box|data/data_wall_paper|history/history_widget|settings/sections/settings_chat|ui/chat/chat_theme|window/section_widget|window/themes/window_theme|window/themes/window_theme_video|window/window_session_controller)\.cpp\.o$')"
echo "$objects"
"$ninja" -f build-Debug.ninja -k 0 $objects
