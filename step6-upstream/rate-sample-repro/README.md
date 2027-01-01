# Delivery-rate overestimate in stock ns-3 TcpRateLinux: minimal reproduction

## Result

On unmodified ns-3-dev (`7db999bf9`), stock `TcpBbr` on a 200 kbps link gets
delivery-rate samples up to **1.50x** the link's payload rate, and its
bandwidth estimate (`max_bw`) sits **1.33-1.50x** above the link for almost the
whole run. This is at 5, 25 and 100 ms one-way delay, with no loss and no
drops. Every over-rate sample comes from one mechanism: the ACK kept the
previous ACK's packet P (same `prior_delivered` and `ack_elapsed`) while
`delivered` grew. Resetting the sample at the start of each ACK removes every
overestimate, with or without the rest of Fix A.

| One-way delay | Stock | Reset only | Fix A (reset + choice of P) | Extra: Piotrowska's `ack_elapsed` change |
|---|---|---|---|---|
| 5 ms | 59 of 498 samples over; max 1.500x; `max_bw` peak 1.50x, above link on 100% of ACKs | 0 of 498; max 1.000x; `max_bw` 1.00x | 0 of 498; 1.000x; 1.00x | 0 of 498; 1.000x; 1.00x |
| 25 ms | 60 of 498; max 1.500x; peak 1.50x, 100% | 0 of 498; 1.000x; 1.00x | 0 of 498; 1.000x; 1.00x | 0 of 498; 1.000x; 1.00x |
| 100 ms | 54 of 490; max 1.333x; peak 1.33x, 99.4% | 0 of 491; 1.000x; 1.00x | 0 of 491; 1.000x; 1.00x | 0 of 491; 1.000x; 1.00x |

"Over" means a usable sample (delivered >= 0, interval > 0) whose
`delivery_rate`, the value BBR uses, is above the link's payload rate. The
ratio is against the payload rate, 192,810 bit/s: 200 kbps x 1448 / 1502 wire
bytes per segment (1448 payload + 32 TCP with timestamps + 20 IPv4 + 2 PPP).
The `max_bw` share counts ACKs after the first second. Full per-log numbers
are in `logs/summary.txt`.

### Cause of each over-rate sample (stock)

| Delay | Over-rate samples | Same P and same `ack_elapsed` as the previous ACK, `delivered` larger | Others |
|---|---|---|---|
| 5 ms | 59 | 55 | 4 |
| 25 ms | 60 | 56 | 4 |
| 100 ms | 54 | 51 | 3 |

The "others" are app-limited samples, around ProbeRTT, where
`delivered/interval` is below the link. For app-limited samples smaller than
the last recorded rate, `GenerateSample()` leaves `m_deliveryRate` unchanged,
so the sample still carries the earlier overestimate. Counted by
`delivered/interval` alone, there are 55, 56 and 51 over-rate samples, and all
of them have the stale-P pattern.

### The original trace, reproduced

From `logs/stock-25ms.csv` (columns t, total_delivered, delivered,
prior_delivered, send_elapsed, ack_elapsed, interval, ..., delivery_rate):

```
6.517360,152040, 8688,143352,0.360480,0.360480,0.360480,...,192809
6.637520,154936,11584,143352,0.360480,0.360480,0.360480,...,257079
```

The second ACK delivers two more segments that share P with the first ACK
(`prior_delivered` 143352). So `ack_elapsed` stays 360.48 ms while `delivered`
goes from 6 to 8 segments: 8 packets over 6 packet times, 257,079 bit/s on a
200 kbps link (1.33x the payload rate). BBR's `max_bw` takes this value.
These are the same numbers as the trace in FIX-LOG ("Stale rate samples in
stock TcpRateLinux", 257 kbps, 8 packets over 360 ms), which came from our
BBRv3 model. Here it is stock `TcpBbr`.

### BBR's bandwidth estimate over time (stock, `max_bw` / payload rate)

- 5 ms: 1.20 at 1 s; 1.50 from about 9 s; brief dips to 1.12-1.17 near 21 s
  and 33 s (when the window's maximum ages out), back to 1.43-1.50.
- 25 ms: 1.20 at 1 s; 1.33-1.40 from 9 s; 1.50 from 25 s, with the same dips.
- 100 ms: 0.73 at 1 s (still in Startup); 1.20 from 5 s; 1.25-1.33 after.

With every fix applied, `max_bw` is 1.00x from the first second (100 ms: from
5 s).

### What the overestimate does not change here

Goodput is about the same in every variant (189.7-192.6 kbps), because one flow with a
deep FIFO saturates the link either way. With the stock estimate, BBR paces
and sizes cwnd from a bandwidth 1.3-1.5x too high; this setup does not measure
the effect of that on queueing delay.

## Setup

`rate-sample-repro.cc`: two nodes, one point-to-point link (200 kbps by
default; one-way delay and run time are arguments), one `BulkSend` flow for
60 s.

- Stock `TcpBbr`, 1448-byte segments, default delayed ACKs (every 2nd
  segment, 200 ms timeout), SACK and timestamps on (ns-3 defaults).
- The FIFO queue disc and the device queue hold 1000 packets each, replacing
  the default FqCoDel. The program counts drops on the devices and in the
  queue disc: 0 in every run.
- Logging: the sender uses `TcpBbrSampleLogger`, a subclass of stock `TcpBbr`
  that prints the sample passed to `CongControl()`, then calls
  `TcpBbr::CongControl()`. `TcpSocketBase::ReceivedAck()` calls
  `GenerateSample()` and passes its result to `CongControl()` whenever
  `HasCongControl()` is true, which it is for `TcpBbr`. So each line is one
  ACK's `GenerateSample()` output, and the program needs no change to ns-3.
  To print `max_bw` it reads `TcpBbr::m_maxBwFilter` through the friend
  declaration `TcpBbr` gives its unit test. The test library is not linked.
  The receiver uses plain `TcpBbr` and is not logged.
- No random loss, one flow, so the runs are deterministic. No seed was varied.

## Variants

All patches are against `7db999bf9`.

- `reset.diff`: reset only. Adds `TcpRateOps::StartSample()`, which clears
  `prior_delivered`, `prior_time`, `send_elapsed`, `ack_elapsed` and
  `is_app_limited`, and calls it at the start of
  `TcpSocketBase::ReceivedAck()`.
- `fixa.diff`: all of Fix A from `step5-core-fixes/core-fixes.patch`: the reset
  plus the new choice of P (the most recently sent packet, as Linux
  `tcp_rate_skb_delivered()`). It leaves out Fix B (the monotonic loss total),
  so the `previousLost` and `lost` lines in `ReceivedAck()` stay stock. Apart
  from those lines it is identical to the Fix A parts of `core-fixes.patch`.
- `piot.diff` (extra, not requested): Piotrowska's one change to
  `TcpRateLinux` from her `dev-bbrv3-fixed` branch. It computes `ack_elapsed`
  in `GenerateSample()` on every ACK instead of in `SkbDelivered()` when P
  changes. See `piotrowska-copy-check.md`.

Reset only and Fix A give different logs but the same counts here. This
setup has no retransmissions, which is where Fix A's choice of P differs
most. Piotrowska's change also removes every overestimate here. It keeps the
old P across ACKs but measures `ack_elapsed` from that same P, so the sample
is a valid rate over a longer window.

## Commands

```
git clone https://gitlab.com/nsnam/ns-3-dev.git ns3 && cd ns3
git checkout 7db999bf9
cp /path/to/rate-sample-repro.cc scratch/
./ns3 configure --build-profile=release \
    --enable-modules=point-to-point,applications,internet,traffic-control \
    --disable-examples --disable-tests --disable-python
./ns3 build scratch/rate-sample-repro

# one run (stock):
./ns3 run --no-build "rate-sample-repro --delay=25ms --duration=60s" > stock-25ms.csv
python3 /path/to/analyze.py stock-25ms.csv

# everything (applies, builds, runs and reverts each patch in the tree):
/path/to/run_all.sh . /path/to/logs
```

Each run takes under a second. Building on one CPU took about 2 hours from
scratch, plus a partial rebuild (21 files) for each header-changing variant.

## Files

| File | What |
|---|---|
| rate-sample-repro.cc | The scratch program |
| reset.diff, fixa.diff, piot.diff | Variant patches against 7db999bf9 |
| run_all.sh | Builds and runs all variants at 5, 25 and 100 ms |
| analyze.py | Counts, ratios, cause check and `max_bw` series |
| logs/VARIANT-DELAY.csv | One line per ACK (the header is in each file) |
| logs/summary.txt | analyze.py output for all 12 logs |
| piotrowska-copy-check.md | Our Piotrowska copy vs her branch (separate check) |
