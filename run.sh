#!/bin/sh
# Usage: ./run.sh <pin kit dir>
# Expected: "PASS: zmm0-31 preserved". On AMD Zen4/Zen5 (EPYC 9V74/9V45) PIN 4.3
# and 4.4 print FAIL (zmm0-7 bytes 32-63 and zmm16-19); Intel CPUs pass.
set -e
P=${1:?pin kit dir}
gcc -O1 -o zmm_app zmm_app.c
$P/intel64/pinrt/bin/pin-g++ -std=c++17 -fPIC -shared -fno-exceptions -fno-rtti -fno-stack-protector \
  -I$P/source/include/pin -I$P/source/include/pin/gen -isystem $P/intel64/pinrt/include/adaptor \
  -I$P/extras/components/include -I$P/extras/xed-intel64/include/xed \
  -Wl,-Bsymbolic -Wl,--version-script=$P/source/include/pin/pintool.ver \
  -o zmm_restore_tool.so zmm_restore_tool.cpp \
  -L$P/intel64/lib -L$P/extras/xed-intel64/lib -lpin -lpinrt-adaptor-static -lxed -lpindwarf -ldwarf -lunwind-dynamic
grep -m1 'model name' /proc/cpuinfo
$P/pin -version | head -1
./zmm_app
$P/pin -t ./zmm_restore_tool.so -- ./zmm_app
