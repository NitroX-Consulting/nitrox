# USD demo workbook — SOFR and US CPI curves, swap revaluation and risk

`NitroX_USD_Demo.xlsx` is the first workbook built on the `xll` add-in from
scratch. It strips a SOFR curve and a US CPI curve, values a small swap book,
and reports its bucketed DV01. **All market data in it is illustrative** (except the FOMC meeting dates, which are the Fed's published calendar):
synthetic levels, not a market record. That is what makes it publishable.

## Open it

1. Build the add-in ([Getting started](../../../docs/user/getting-started.md#building-the-excel-add-in)) and open `build\NitroX.xll`
   in Excel. Excel 64-bit only.
2. Open `NitroX_USD_Demo.xlsx`. Everything calculates on load.

## Sheets

| Sheet | What it holds |
|---|---|
| ReadMe | Conventions and a sheet map |
| Market | Valuation date (2026-11-30), the market parameters, the global curve set |
| USD | SOFR and US CPI conventions, 18 OIS quotes and, under them, four SR3 futures Z26 to U27 (code, price; convexity computed from a lognormal vol, with a per-contract override; one `nxData.Sr3Future` object per contract, which the curve takes in), 9 CPI zero-coupon quotes, the curve build, and a repricing check per quote and per future |
| SOFR Inputs | Special days (fixing date + jump in bp: turn of year/quarter/month, or any date), FOMC effective dates with an on/off switch: the Fed's published calendar (2026, the revised 2027 schedule of 2026-11-12, January 2028), each the day after the decision as the Fed's implementation notes state; the rest of 2028 is extrapolated from the Fed's usual pattern (a Source column gives the rule per date, e.g. the November meeting after Election Day as in 2020 and 2024) |
| History | One year of daily SOFR fixings, three years of monthly US CPI |
| Swaps | The SOFR book (spot, forward-start and seasoned SOFR swaps: par rate, PV, PV01, book PV) and the CPI book (five US CPI zero-coupon swaps, one seasoned, with its PV) |
| Risk | `nxPortfolio.CalcShapeRisk` against the SOFR shape: DV01 and equivalent receive-fixed notional per bucket. Top to bottom: inflation risk (DV01 and equivalent ZC notional per CPI quote), the SOFR bucketed DV01 of both books, and special-day risk (DV01 and equivalent overnight notional per special day) |
| OIS Graph | 378 one-business-day SOFR swaps from the valuation date, 18 months out (past the end of the futures strip on 2027-12-15, so it shows the OIS section taking over), (fixing, next business day, O/N rate, change vs the day before, special-day reason) and their chart: a step line, flat between FOMC dates and over weekends, with a red marker on each special day's spike |

Light-yellow cells are inputs, dark red cells are results, grey cells are object handles.
A positive notional receives fixed.

## What it checks on itself

- Every OIS quote, SR3 future and CPI zero-coupon quote reprices to within
  1e-8 bp.
- Each special day's overnight forward sits its jump above the day before.
- The OIS Graph sheet's rate on a special day is the SOFR Inputs sheet's Model O/N for it, by the same formula.
- Book PV equals the sum of the trade PVs.

## Rebuild it

The workbook is generated; edit the inputs in `market_data.py`, not the file:

```
python build_workbook.py            # writes NitroX_USD_Demo.xlsx here
```

Needs `openpyxl`. `build_workbook.py` lays out the sheets; `sheet_sofr_inputs.py`
fills SOFR Inputs and the SR3 futures block on USD, `sheet_ois_graph.py` the OIS
Graph, `sheet_risk_*.py` the inflation and special-day risk; `xlhelpers.py`
holds the cell styling.

## Conventions worth knowing

- **Special days.** The add-in applies a jump on date D as `exp(−rate/365.25)`,
  one calendar day, and ignores `DiracBasis`. The sheet converts "jump in bp on a
  fixing" into that: × days to the next business day (three over a weekend),
  × 365.25/360, booked on the period's end.
- **Convexity.** Ho-Lee, no mean reversion: over the reference quarter [S, E]
  (years from the valuation date, δ = E − S),
  CA = (σ²/δ) · ∫ₛᴱ (E·t − t²/2) dt = (σ²/δ) · (E(E² − S²)/2 − (E³ − S³)/6),
  about ½σ²·S·E. σ is a normal vol: the lognormal vol input (20%) × the
  futures rate. A value in Override (bp), e.g. a Bloomberg quote, replaces it.
- **Sensitivities: 0.01 bp shift, shown per 1 bp.** First-order, no convexity.
  The Risk sheet's yellow Bump (bp) cell (0.01) drives the CPI and special-day
  risk; `CalcShapeRisk` and the ZC PV01 use 0.01 bp internally.
- **Special-day risk.** Bump one day's jump by the small bump, rebuild the curve
  from the same quotes (it re-fits), revalue the book and scale to 1 bp: that is
  the DV01. The notional is
  the receive-fixed SOFR swap over exactly that fixing's period with the same
  DV01 to the same bump, in USD mm.
- **Inflation risk.** Bump one CPI zero-coupon quote by the small bump, rebuild
  the CPI curve on the same SOFR discount curve, revalue the CPI book and scale to
  1 bp: that is the DV01. The notional is the receive-fixed ZC swap at that tenor
  with the same DV01 to the same bump, in USD mm; a 20mm 10Y receiver shows
  exactly +20.000.
- **Futures.** Each row creates an SR3 object (column P,
  `nxData.Sr3Future(code, price, convexity in bp)`); the library works out the
  IMM quarter from the code, and Forward used (column M) is read back from the
  object, (100 − price) − convexity. `nxData.OisIndex` takes the column of
  objects as its `Futures` argument. Every OIS tenor is quoted:
  the add-in gives the SR3 strip priority (pillar rule 4) and drops any swap
  maturing from the first priced future's start to the last one's end + 14 days.
  The strip's two dates sit beside the futures block (USD!R28:R29), and the OIS
  Diff column shows "dropped: futures" for those tenors. A blank futures price
  drops that contract, and so does clearing its whole row; a row with only one
  of its dates is refused, by row number.
- **Start `0D`** is spot. The add-in refuses an omitted `Start`.
- **OIS Graph chart.** A line chart on a date axis over two points per swap,
  (fixing, rate) and (next business day, rate): two points on one date draw the
  jump, so the line steps. Its rate axis floor (2.50%) is set at build time from
  the lowest SOFR quote less 0.5%, because Excel would otherwise start it at 0%
  and flatten the month-end spikes.
- **Errors come back as text**, so test results with `ISNUMBER`, not `IFERROR`.
