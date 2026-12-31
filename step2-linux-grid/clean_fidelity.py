#!/usr/bin/env python3
"""Step 2: score the clean draft-07 port against the Linux kernel grid.

Reuses linux-lab/compare/fidelity_data.py unchanged (same bins, window and
distance), with these variants. Result folders live in linux-lab/results
(copied from the VMs' /root/lab). Writes fidelity_scores.csv and
fidelity_percfg.csv next to this script.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
COMPARE = os.path.join(HERE, "..", "..", "linux-lab", "compare")
sys.path.insert(0, COMPARE)
import fidelity_data as fd  # noqa: E402

fd.VARIANTS = [
    ("clean_ietf", "Clean port, draft-07 constants", ["ns3out_clean_s1", "ns3out_clean_s2", "ns3out_clean_s3"]),
    ("clean_lnx", "Clean port, Linux constants", ["ns3out_cleanlnx_s1", "ns3out_cleanlnx_s2", "ns3out_cleanlnx_s3"]),
    ("linux_port", "Linux-shaped port with ns-3 core changes (Nov 12)", ["ns3out_cred_s1", "ns3out_cred_s2", "ns3out_cred_s3"]),
    ("aug31", "First port (Aug 31)", ["ns3out_aug31_s1", "ns3out_aug31_s2", "ns3out_aug31_s3"]),
]
fd.OUT = HERE

if __name__ == "__main__":
    fd.main()
