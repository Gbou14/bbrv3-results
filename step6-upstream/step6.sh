#!/bin/bash
# Step 6: examples + tests + -Werror build of the clean tree, then the full test.py.
cd ~/ns3clean
while pgrep -f "seeds.sh 30" >/dev/null; do sleep 30; done
mkdir -p step6
./ns3 configure -d debug --enable-examples --enable-tests --enable-werror > step6/configure.log 2>&1; echo "CONFIGURE EXIT $?" >> step6/configure.log
nice ./ns3 build -j 2 > step6/build.log 2>&1; echo "BUILD EXIT $?" >> step6/build.log
grep -n "warning:\|error:" step6/build.log | grep -i bbr > step6/bbr-warnings.txt
./build/examples/tcp/ns3-dev-tcp-bbr-v3-example-debug --duration=20 > step6/example.txt 2>&1; echo "EXAMPLE EXIT $?" >> step6/example.txt
nice ./test.py --jobs 2 > step6/testpy.log 2>&1; echo "TESTPY EXIT $?" >> step6/testpy.log
echo STEP6 DONE >> step6/testpy.log
