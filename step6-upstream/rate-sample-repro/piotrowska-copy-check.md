# Piotrowska copy check

Question: is the Piotrowska model we ran in step 3 the same code as her
published branch, and does her branch change anything outside the model
(delivery-rate sampling, `TcpRateLinux`, `TcpSocketBase`)?

## What was compared

- **Our copy:** `step3-other-ports/harness/bbrv3-compare/tcp-bbr-piot.{h,cc}`
  (md5 `48024206...` for .h, `027045f7...` for .cc). These are the files the
  step-3 harness builds, as class `ns3::TcpBbrPiot`, on the stock ns-3 tree of
  branch `bbrv3-clean` (parent commit `7db999bf9`).
- **Her branch:** `dev-bbrv3-fixed` of
  https://gitlab.com/agnieszka.brachman/ns-3-dev, head `5cd4b02` (14 May 2024).
  Her commits sit on upstream ns-3-dev commit `d5f9dc2` (committed 15 Jan
  2024; her first commit on top is `c03642b`, 19 Jan 2024).

Commands (shallow clone of her branch, then the rename undone before diffing):

```
git clone --depth 60 --single-branch -b dev-bbrv3-fixed \
    https://gitlab.com/agnieszka.brachman/ns-3-dev.git piot
git -C piot diff --stat d5f9dc2 5cd4b02
sed -e 's/TcpBbrPiot/TcpBbr/g; s/TCPBBRPIOT_H/TCP_BBR_H/g; s/tcp-bbr-piot/tcp-bbr/g' \
    tcp-bbr-piot.cc | diff <(git -C piot show 5cd4b02:src/internet/model/tcp-bbr.cc) -
```

## 1. Our copy vs her model files

After undoing the rename (`TcpBbr` -> `TcpBbrPiot`, which also renames the
TypeId, log component and include guard), the only differences are:

| File | Her branch | Our copy | Effect |
|---|---|---|---|
| tcp-bbr.h | `#include "tcp-congestion-ops.h"`, `"windowed-filter.h"` | `"ns3/tcp-congestion-ops.h"`, `"ns3/windowed-filter.h"` | Build only: the copy lives outside `src/internet/model`. |
| tcp-bbr.h | guard `TCPBBR_H` | guard `TCPBBRPIOT_H` | Rename. |
| tcp-bbr.cc | `MakeEnumAccessor(&TcpBbr::m_variant)` | `MakeEnumAccessor<BbrVar>(&TcpBbrPiot::m_variant)` | Build only: the newer ns-3 we build against needs the template argument. |

Everything else in both files is identical, including the integer-division
constants (`m_bbrBeta {3/10}`, `m_lossThresh {2/100}`,
`m_inflightHeadroom {15/100}`, `m_ecnFactor {1/3}`) and the default
`BBRVariant` of BBRv1. So the model we ran is her published model.

## 2. Everything else her branch changes

`git diff --stat d5f9dc2 5cd4b02`:

| Path | Change | In our runs? |
|---|---|---|
| src/internet/model/tcp-bbr.cc, .h | Her BBRv1/v2/v3 model, replacing stock `TcpBbr` in place (+1314/+385 lines) | Yes, as `TcpBbrPiot` (section 1) |
| src/internet/model/tcp-rate-ops.cc | Moves the `ack_elapsed` computation (3 lines, section 3) | **No** |
| src/internet/test/tcp-bbr-test.cc | Comments out two calls (`EnterProbeBW()`, `EnterProbeRTT()`) whose signatures she changed, so the stock BBR test still builds | No (test only) |
| scratch/bbr-scenario1.cc, 2a, 2b, 4, 5; run_tcp.sh | Her simulation scenarios and run script | No |
| scratch/scratch-simulator.cc | Deleted | No |
| README.md, .gitignore | Paper description; ignore rules | No |

She changes **nothing in `TcpSocketBase`**, `TcpTxBuffer` or any other TCP file.
The `TcpRateLinux` change is the only change outside her model, and our
step-3 runs did not include it: they used stock ns-3 `7db999bf9`, whose
`tcp-rate-ops.cc` has upstream's own fix for the same line instead.

## 3. Her `TcpRateLinux` change, and how it compares with Fix A

Three versions of the `ack_elapsed` line exist:

| Version | Where `ack_elapsed` is computed | Value |
|---|---|---|
| Upstream at her base `d5f9dc2` | `SkbDelivered()`, only when P is replaced | `now - m_rateSample.m_priorTime`, i.e. the *previous* P's delivered time (a bug) |
| Upstream from Feb 2024 (`175945030`, "fixes #1026"), so also `7db999bf9` | `SkbDelivered()`, only when P is replaced | `now - skbInfo.m_deliveredTime` (the new P) |
| Her branch (`4623901`, 18 Mar 2024) | `GenerateSample()`, on every ACK | `now - m_rateSample.m_priorTime` (the current P) |

Her version fixes the same base bug as upstream #1026, but in a way that also
refreshes `ack_elapsed` on every ACK. In stock `7db999bf9`, `ack_elapsed` is
set only when P changes. So when an ACK keeps the previous ACK's P, the old
`ack_elapsed` is divided into a larger `delivered`. That is the overestimate
the reproduction in this folder measures. With her change, a kept P gives
`delivered` and `ack_elapsed` measured from the same point, so the sample is a
valid rate over a longer window rather than an overestimate.

Compared with Fix A (`core-fixes.patch`, the `StartSample()` reset plus the
new choice of P):

- **Same aim, different mechanism.** Both stop a stale `ack_elapsed` from
  being paired with a newer `delivered`. Fix A starts a fresh sample on each
  ACK, as Linux `tcp_ack()` does. Hers keeps the sample across ACKs and only
  recomputes `ack_elapsed`.
- **Choice of P.** Fix A picks P as the most recently sent packet this ACK
  delivers (Linux `tcp_rate_skb_delivered()` with `tcp_skb_sent_after()`).
  Hers, like stock, replaces P only when a packet has a strictly larger
  `P.delivered`, and keeps an older P across ACKs otherwise. Her samples can
  therefore span several ACKs, and `send_elapsed` still comes from that older
  P. Linux never carries P across ACKs.
- **Retransmissions.** Fix A breaks ties by send time, so a retransmitted
  packet (sent later, smaller `P.delivered`) can be P, as in Linux. Hers does
  not.
- **Invalidated samples.** When stock invalidates a sample
  (`interval < min_rtt`), it zeroes `m_priorTime` but keeps `m_priorDelivered`.
  With no per-ACK reset, the following ACKs that share that P give invalid
  samples until a packet with a larger `P.delivered` arrives. This is so in
  both stock and her version; Fix A's reset avoids it.

Measured on the reproduction in this folder (`piot.diff`, 200 kbps, stock
`TcpBbr`): her change removes every overestimate at 5, 25 and 100 ms, as the
reset and Fix A do (0 samples above the link's payload rate; `max_bw` 1.00x,
against 1.33-1.50x in stock). In this setup there are no losses or
retransmissions, so the differences listed above between her change and Fix A
do not show.

## What this means for the paper

- The model in our step-3 comparison is her published model, built unchanged
  except for the rename and two build-only edits.
- Her branch's one core change (the `ack_elapsed` line) was not in our runs,
  so it cannot explain her grid or loss-sweep scores there.
- The overlap with Fix A that a reviewer may ask about is real: her change
  also removes the stale-sample overestimate in the reproduction. Fix A goes
  further, restoring Linux's per-ACK sample and choice of P; that difference
  is not measured here.

Caveat: this checks the harness copy in this repo. The VMs where the runs
happened were stopped at the time of this check; the harness scripts build
this copy.
