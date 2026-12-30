# Login corrections, 2026-11-26

Production changes: SV config default account, character navigation repeat,
existing-character MotD presentation/acknowledgement, login background preparation.
No legacy or protocol changes; no permanent test suite expansion.

## Reproduce

Run from repository root:

```sh
python3 .scratch/sv-ui-c015-c016/fixes-login/run-account-arrows.py
make -C src -f makefile.sv -f ../.scratch/sv-ui-c015-c016/fixes-login/check.mk -j4 login-motion-trace login-motd-trace
python3 tests/sv_test_display.py --mode headless -- .scratch/sv-ui-c015-c016/fixes-login/motion-trace
python3 .scratch/sv-ui-c015-c016/fixes-login/run-motd.py
python3 .scratch/sv-ui-c015-c016/fixes-login/run-motd.py c011-birth
SV_C015_PLAY_SILENT=1 python3 .scratch/sv-ui-c015-c016/fixes-login/run-motd.py
```

All SDL runs use the invisible display wrapper and dummy audio. Socket tests
require permission to create loopback sockets when sandbox blocks them. Profiles
and library copies are temporary. Tests never use personal credentials.

`account-arrows-red.log` is the original failure; expanded GREEN covers default,
explicit account, Up/Down repeats, bounds, no repeated confirmation/Tab, release.

`motion-red.log` captured the pre-fix production renderer (rotation224.2ms versus
ordinary13ms; delayed-frame geometry jump10.97px). `motion-green.log` contains
rotation24.8ms, delayed-frame jump0.169px, ready/not-ready transitions and resize
stale-kernel rejection with no extra main-thread PNG decode. Wrapper observes real
SDL background destination calls and PNG decode thread; deterministic time and
worker publication readiness are injected. Renderer/real PNGs remain production.
Worker reset/cleanup and pending destruction are exercised. First open and active
background re-filter on resize remain synchronous; physical GPU pacing untested.

`motd-baseline-red.log` is the same narrow harness linked with the two prior
production functions under `before/`, extracted from HEAD (working source never
reverted). It returns1: visits2/wait_after1. `motd-green.log` returns0 with
visits1/wait_after0/prepared1. The first experimental `motd-red.log` also captures
the exact symptom, but ends in an unrelated old stock deferred-count assertion
because the added ACK delay changes when subsequent startup data is consumed.
The final harness retains that controlled peer and calls the real endpoint but
checks only the relevant outcome; no alternative login implementation exists.

`birth-native.log` runs the current production native birth driver and its
existing assertions, PASS. The separate historical guide-motd fixture experiment
in `birth-ack.log` missed its own800ms pre-PLAY deadline and is not PASS evidence.
Its throwaway runner/binary are retained solely to explain that experiment.

`motd-timeout.log` checks that retained MotD is replaced by the real five-second
PLAY timeout error, cancellation closes the transport, and no preparation escapes.
The user did not provide the original historical issue10 error; this run does not
claim to identify or resolve that issue.

Detailed follow-up for the final stale SDL texture diagnostic: [analysis](texture-timeout-analysis.md). Production render API failure count0; final text comes from existing NULL-slot cleanup in graphics reset, after the actual timeout error was shown.
