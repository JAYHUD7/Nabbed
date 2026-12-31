#!/bin/bash
# Builds Nabbed on Linux with mingw-w64. Pass file names to rebuild only those, for example: bash b.sh ui library
# Nabbed Studio, the editor app: O=obj-studio EXTRA=-DNABBED_STUDIO OUTN=NabbedStudio.exe bash b.sh
set -e; cd "$(dirname "$0")"; T=x86_64-w64-mingw32; CXX=$(command -v $T-g++-posix || command -v $T-g++); O=${O:-obj}; mkdir -p "$O" out
F="-std=c++17 -Os -municode -Wall -Wno-unknown-pragmas -Wno-misleading-indentation -Wno-format -ffunction-sections -fdata-sections ${NABBED_REPO:+-DNABBED_REPO=\"$NABBED_REPO\"} $EXTRA"
P=com.nabbed.clips; if [ ! -f out/$P.streamDeckPlugin ] || [ deck/deck.cpp -nt out/$P.streamDeckPlugin ]; then rm -rf "$O/deck"; mkdir "$O/deck"; cp -r deck/$P.sdPlugin "$O/deck/"; $CXX -std=c++17 -Os -municode -mwindows -static -s deck/deck.cpp -o "$O/deck/$P.sdPlugin/nabbed-deck.exe" -lwinhttp -lshell32 -ladvapi32; (cd "$O/deck"; rm -f p.zip; zip -qr p.zip $P.sdPlugin); mv "$O/deck/p.zip" out/$P.streamDeckPlugin; fi
R=out/rtc-mingw; bash rtc/get.sh $R -DCMAKE_SYSTEM_NAME=Windows -DCMAKE_SYSTEM_PROCESSOR=x86_64 -DCMAKE_C_COMPILER=$(command -v $T-gcc-posix || command -v $T-gcc) -DCMAKE_CXX_COMPILER=$CXX -DCMAKE_RC_COMPILER=$T-windres
F="$F -DRTC_STATIC -Iout/rtc-src/ldc/include -Iout/rtc-src/mbed/include"
pids=(); for f in ${@:-engine media ui library ocr feeds setup phone store share talk}; do $CXX $F -c $f.cpp -o "$O/$f.o" & pids+=($!); done; for p in "${pids[@]}"; do wait $p; done
$T-windres app.rc "$O/res.o"
$CXX -municode -mwindows -static -s -Wl,--gc-sections "$O"/{engine,media,ui,library,ocr,feeds,setup,phone,store,share,talk,res}.o -o out/${OUTN:-Nabbed.exe} -L$R/lib -ldatachannel-static -ljuice-static -lusrsctp -lmbedtls -lmbedx509 -lmbedcrypto -liphlpapi -ld3d11 -ldxgi -lmfplat -lmfreadwrite -lmfuuid -lmf -lole32 -loleaut32 -lshell32 -lshlwapi -luser32 -lgdi32 -ladvapi32 -lversion -ld2d1 -ldwrite -ldwmapi -lwindowscodecs -luuid -lksuser -lmsimg32 -lcomdlg32 -lavrt -lwinhttp -lws2_32 -lbcrypt -lwinmm -lcrypt32
ls -la out/${OUTN:-Nabbed.exe}
