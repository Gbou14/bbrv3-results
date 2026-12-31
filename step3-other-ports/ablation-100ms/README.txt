Ablation and check data behind the port comparison section of the paper.

ablation_peracktest_100ms.csv   this work: kind same = unchanged control, perack = per-ACK too-high test
ablation_constants_100ms.csv    Piotrowska's model: kind asis = as published, fixc = three constants set to the draft values
loss_piotrowska.csv             random-loss sweep, as_is and fixed constants
ack_loss_trace/                 loss reported per ACK, our model, 50 Mbps, 100 ms, seed 1
                                (file name: test used, buffer in BDP; lines: time, lost bytes, bytes in flight, segment size)
per_ack_test.diff               change to our model; active only when BBR_ACK_CHECK is set
piotrowska_constants.diff       change to her header

The bad_ac and st_ac columns (from acked bytes) are the ones used in the paper.
Link the harness against the same ns-3 libraries as the stock harness. Linking the
ns-3 test libraries as well changes the simulation results.
