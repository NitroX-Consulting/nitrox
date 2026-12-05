# Vendored `xll`

Keith Lewis's [`xlladdins/xll`](https://github.com/xlladdins/xll), **MIT**, vendored as
source at a pinned commit. Not a submodule, not tracked against upstream — this is code we
own now. [RFC 001](../../docs/rfcs/001-excel-layer-xll-migration.md) records why.

| | |
|---|---|
| Upstream | https://github.com/xlladdins/xll |
| Pinned commit | `481178bced1022f0b36b582388b79a6eabe1a11f` |
| Commit date | 2023-11-27 (`trim cusip`) |
| Licence | MIT — verbatim copy in [`LICENCE.md`](LICENCE.md) |
| Vendored | 2026-09-21 |
| Size | 30 files, 5,101 lines |

Upstream has been static since Nov 2023. That is acceptable precisely because the generator
(`scripts/xllgen/`) writes the registrations, shims, argument parsing, choice dispatch,
exception adapter and handle registry. What we take from `xll` is the ~5k lines below, which
we then maintain ourselves.

## What was NOT vendored

**Microsoft's XLL SDK files — `XLCALL.H`, `XLCALL.CPP`, `XLCALL32.LIB`** (and the `x64`
variant). Upstream ships them, but the Excel 2013 XLL SDK redistribution terms cover these
three files specifically, and a third party's decision to ship them does not grant us the
right to. Take them from Microsoft's own download under their EULA and point
`NITROX_XLCALL_DIR` at that directory. **The compiled `.xll` is unaffected** — only the SDK
sources are restricted. `defines.h` is the sole file that includes `XLCALL.H`, so this is one
seam rather than a scatter.

Also left behind, as unnecessary once the generator exists:

| Path | Lines | Why |
|---|---|---|
| `macrofun/` | ~2.9k | macro-sheet functions, paste-function UI, install helpers — the generator emits our registrations and we do not use the macro layer |
| `utility/` | ~0.2k | `xll_throttle.cpp` only |
| `test/`, `xll_project/`, `xllproject/` | — | samples and VS templates |
| `xll.sln`, `*.vcxproj`, `*.props`, `*.nuspec` | — | we build with CMake |
| `xll.msi`, `setup.exe`, `*.zip`, `images/`, `docs/`, `talk.*` | — | installers, binaries, slides |

## Local changes

Every edit is marked with a `NITROX` comment in the source. All three are the defects
RFC 001 recorded under *"Fix on the way in"*, re-read and confirmed still present at the
pinned commit on 2026-09-21.

1. **`handle.h` — `erase()` never cleaned `caller`.** *Fixed.* It cleaned `ps` and
   `handle_typename` only, leaking an `OPER` per handle and leaving a stale cell address
   keyed on a pointer the allocator may hand out again; a later handle reusing that address
   inherits the dead entry, and `is_temporary()` can then delete a live object.

2. **`handle.h` — the move constructor did not null the source.** *Fixed.*
   `handle(handle&& h) : p(h.p) {}` left the moved-from handle still owning the pointer, so
   it erased the object in its destructor. Nulling it makes `p == nullptr` reachable in
   `~handle()`, so `is_temporary()` gained a null test — without it every moved-from
   destruction inserted a null key into `caller` via `operator[]`.

3. **No synchronisation on any handle container.** *Deliberately **not** fixed.* See the long
   comment above `safe_pointers` in `handle.h`. The honest fix is not a lock: one would have
   to be held across the `Excel(xlfCaller)` / `Excel(xlCoerce)` callbacks inside `handle<T>`'s
   constructors — a re-entrant call into Excel — which trades a data race for a deadlock.
   RFC 001 offers the alternative and `XLL-H2` makes it binding: **nothing may be registered
   thread-safe until this is resolved.** That is enforced rather than remembered —
   `python3 -m xllgen validate` prints a note for every `ThreadSafe` function in the model,
   and there are five today (`nxBermudian`, `nxBermudian_ATM`, `nxBermudianNoCalib`,
   `nxBermTrigger`, `nxLoanTrigger`). Locking these containers would not be sufficient on its
   own in any case: our own curve caches fill lazily and are equally unsynchronised.

## Building

Windows only and off by default. As of 2026-09-23 the same option also builds `NitroX.xll`
itself (the `nitrox_xll` target), which **loads in 64-bit Excel and answers formulas** — see
[`docs/reference/08-excel-addin.md` §6](../../docs/reference/08-excel-addin.md#6-the-xll-backend-phase-3).
The generated adapters are not linked into it yet: that waits on the `In`/`Out` backend behind
`NitroxXll/NitroX/runtime/nx_host.h`.

```
cmake -S . -B build -DNITROX_BUILD_XLL=ON -DNITROX_XLCALL_DIR=C:/path/to/xlsdk
cmake --build build --target xll
```

`third_party/xll/CMakeLists.txt` encodes three facts from the 2026-09-21 build spike, each of
which silently breaks the build if dropped:

1. **`defines.c` is C, not C++** — C99 designated array initializers.
2. **`UNICODE`/`_UNICODE` are mandatory** — without them `XCHAR` stays narrow and
   `register.h:49` / `addin.h:22` fail outright.
3. **The x64 import library lives under `x64/`** — the one beside the headers is x86 and
   fails an x64 link with `LNK4272`.

4. **`XLL.ALERT.LEVEL` does not register.** *Worked around in our code, vendored copy
   untouched.* Found 2026-09-23, on the first load of `NitroX.xll` in Excel. `error.cpp`
   declares `xll_alert_level_` with C++ linkage, so `Register()` asks Excel for
   `?xll_alert_level_`, and Excel refuses it — the same failure our own probes hit until they
   were made `extern "C"`. `xll` then reports it with `Excel(xlcAlert, ...)`: a **modal**
   dialog, raised inside `xlAutoOpen`, **on every load**, which
   `Application.DisplayAlerts = false` does not suppress because it is a macro-sheet alert
   rather than an Excel UI alert. An unattended run — CI, or driving Excel over COM — stops
   dead on it.

   `NitroxXll/NitroX/xll/nx_xll_main.cpp` clears `AddIn::Map` in its `Auto<Open>` hook, which
   runs before `xlAutoOpen` walks that map. That fixes the dialog and also keeps `xll`'s own
   `XLL.*` diagnostic functions out of NitroX's function list, where they have no business
   being. Nothing in `third_party/` is edited, so the pinned commit still describes what is
   here.

   The transferable fact: **Excel resolves the procedure name literally**, so the 320
   generated adapters being `extern "C"` is load-bearing, not incidental.

## Known upstream gaps, not yet addressed

- **No Function Wizard detection.** `xll` has none, and 150 of our 160 functions return
  `#N/A` in the wizard today. RFC 001 plans the documented `bosa_sdm_xl*` check (~60 lines);
  xlOil's `Caller.cpp` is a working Apache-2.0 reference, with the attribution conditions
  RFC 001 spells out.
- **`xlAddInManagerInfo12` is commented out upstream**, so the add-in is not named in Excel's
  options dialog. Confirmed absent from the exports in the spike build. Uncomment when wanted.
- `xlAutoRegister12` is likewise commented out.
