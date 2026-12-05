# Contributing

Issues and pull requests are welcome. NitroX is maintained by a small team, so
reviews may take a few days.

## What helps most

- **Holiday calendars.** Calendars are rules plus published dates, and they go
  stale: a new holiday, a moved one, an Islamic-calendar date announced for
  next year. A pull request that adds or corrects one, with a link to the
  official source, is the most useful contribution there is. The calendars
  live in `CommonSources/Implementation/NX_Holidays.cpp`; their tests are in
  `tests/test_holidays.cpp`.
- **Bugs with a reproduction.** A few quotes and the curve or price you
  expected, or a workbook that shows the problem.
- **Documentation fixes** in `docs/user/`.

For a larger change (a new instrument, a new interpolation), please open an
issue first so we can agree on the approach before you write it.

## Building and testing

```sh
cmake -S . -B build -DNITROX_WARNINGS_AS_ERRORS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

CI runs the same on clang and gcc (Linux) and MSVC (Windows), plus a build
under AddressSanitizer and UndefinedBehaviorSanitizer. A pull request needs a
green CI. Changes to the demo workbook's generator also run
`pytest tests/excel`.

Please add a test for a fix or a feature: the tests in `tests/` are small
programs, one per area, registered with CTest.

## Licence

By contributing you agree that your contribution is licensed under the
project's [BSD-3-Clause licence](LICENSE).
