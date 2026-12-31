#!/bin/bash
# Step 6, all modules: fresh copy of the clean tree, every module, examples,
# tests, -Werror, then the full test.py. Waits for the step-4 runs to finish so
# grid wall times are not disturbed.
while ! sudo grep -q "STEP4 DRIVER DONE" /root/lab/grid_step4.log 2>/dev/null; do sleep 120; done
rsync -a --exclude build --exclude cmake-cache --exclude 'appA-seeds' --exclude 'step6*' ~/ns3clean/ ~/ns3clean-full/
cd ~/ns3clean-full && mkdir -p step6full
./ns3 configure -d debug --enable-examples --enable-tests --enable-werror > step6full/configure.log 2>&1; echo "CONFIGURE EXIT $?" >> step6full/configure.log
nice ./ns3 build -j 4 > step6full/build.log 2>&1; echo "BUILD EXIT $?" >> step6full/build.log
nice ./test.py --jobs 4 > step6full/testpy.log 2>&1; echo "TESTPY EXIT $?" >> step6full/testpy.log
