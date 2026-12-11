# Timeout SDL diagnostic investigation

Production source was not changed. `texture-observe.c` only wraps/delegates real
SDL functions and records failure returns, NULL destruction and call stacks.
Binary uses `-no-pie`, so `addr2line` can resolve observed addresses.

Command:

```sh
make -C src -f makefile.sv -f ../.scratch/sv-ui-c015-c016/fixes-login/check.mk -j4 login-texture-observe
SV_FIX_OBSERVE=1 SV_C015_PLAY_SILENT=1 python3 .scratch/sv-ui-c015-c016/fixes-login/run-motd.py
```

Evidence: `texture-timeout-observe.log`.

Observed sequence:

1. Initial startup already sets `Parameter 'texture' is invalid` by calling real
   `SDL_DestroyTexture(NULL)` from `settings/graphics.c:38` (`dispose_entry`) and
   shell reset with empty caches. These do not produce failed render calls.
2. Real endpoint draws/presents the intended five-second PLAY timeout reason.
3. Endpoint polls Escape, then closes its actual socket. No preparation escapes.
4. Cleanup calls `sv_graphics_reset_renderer` (`settings/graphics.c:45`), which
   unconditionally destroys empty texture slots. Its `SDL_DestroyTexture(NULL)`
   is the last newly introduced texture error before the final diagnostic.
   Resolved stack: graphics reset → preparation destruction →
   `sv_login_flow_end_attempt` (`flow.c:847`) → `run_contact` (`native-run.c:839`).
5. `sv_endpoint_run` (`native-run.c:1598`) prints the current `SDL_GetError()` when
   its result is nonzero. Result1 is expected for this transport timeout, but the
   current SDL error was overwritten during cleanup, so the diagnostic text
   misidentifies the cause.

Observed `SDL_RenderTexture`, `SDL_SetTextureAlphaMod`, and
`SDL_SetTextureBlendMode` failure count:0. The error is introduced by a NULL
cleanup call in unchanged production code, not a failed live texture render or
an async background texture lifetime regression. The actually presented reason
remains the intended PLAY timeout; that is captured independently of SDL error.

The final peer thread status=-1 after global SDL teardown is not used as proof
of success. The relevant transport outcome is independently `closed=1` and the
observed Escape in the native loop. This investigation does not change cleanup
or diagnostic ownership; improving generic SDL error preservation is separate
from the current UI fixes.
