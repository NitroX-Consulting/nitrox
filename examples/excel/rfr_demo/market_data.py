"""
Illustrative USD market data (SOFR and US CPI) for the NitroX RFR demo workbook.

Every number here is SYNTHETIC: plausible in level and shape for late 2026,
but not taken from any data vendor, so the workbook can be published without
redistribution restrictions. Nothing here should be read as a market record.

The module is pure data plus two small generators (daily RFR fixings and a
monthly CPI history), so the workbook builder never invents a number itself.
"""

from __future__ import annotations

import datetime as dt
import math
from dataclasses import dataclass, field

VALUATION_DATE = dt.date(2026, 11, 30)  # a Monday, so spot is unambiguous


@dataclass(frozen=True)
class RfrIndex:
    """
    One overnight rate, its conventions and its market.

    Attributes:
        ccy (str): Currency code, also the holiday calendar.
        name (str): Index name as the add-in will know it (upper case).
        basis (str): Day count of the float and fixed legs (MM = Act/360, A5 = Act/365F).
        overnight (float): Today's overnight rate, decimal.
        tenors (list[str]): OIS swap tenors.
        quotes (list[float]): OIS par rates, decimal, aligned with ``tenors``.
        steps (list[tuple[dt.date, float]]): Fixing history as (from date, level) steps.
    """

    ccy: str
    name: str
    basis: str
    overnight: float
    tenors: list[str]
    quotes: list[float]
    steps: list[tuple[dt.date, float]]


@dataclass(frozen=True)
class CpiIndex:
    """
    One inflation index, its conventions and its market.

    Attributes:
        ccy (str): Currency code.
        name (str): Index name as the add-in will know it (upper case).
        lag_months (int): Observation lag of the zero-coupon swaps, in months.
        interpolated (bool): True if the reference CPI is interpolated daily.
        tenors (list[str]): Zero-coupon inflation swap tenors.
        quotes (list[float]): ZC swap rates, decimal, aligned with ``tenors``.
        base_level (float): CPI level of the first published month.
        annual_growth (float): Trend used to generate the published history.
        seasonality (list[float]): 12 additive monthly coefficients, Jan..Dec.
    """

    ccy: str
    name: str
    lag_months: int
    interpolated: bool
    tenors: list[str]
    quotes: list[float]
    base_level: float
    annual_growth: float
    seasonality: list[float] = field(default_factory=lambda: [0.0] * 12)


OIS_TENORS = ["1W", "1M", "3M", "6M", "9M", "1Y", "18M", "2Y", "3Y", "4Y", "5Y",
              "7Y", "10Y", "12Y", "15Y", "20Y", "25Y", "30Y"]

ZC_TENORS = ["1Y", "2Y", "3Y", "5Y", "7Y", "10Y", "15Y", "20Y", "30Y"]


def next_month(day: dt.date) -> dt.date:
    """
    First day of the month after ``day``'s month.

    Args:
        day (dt.date): Any date.

    Returns:
        dt.date: The 1st of the following month.
    """
    return dt.date(day.year + day.month // 12, day.month % 12 + 1, 1)


def _pct(values: list[float]) -> list[float]:
    """
    Convert percentages to decimals, rounded so the sheet shows clean inputs.

    Args:
        values (list[float]): Rates in percent.

    Returns:
        list[float]: Rates as decimals.
    """
    return [round(v / 100.0, 8) for v in values]


RFRS: list[RfrIndex] = [
    RfrIndex(
        ccy="USD", name="SOFR", basis="MM", overnight=0.0363,
        tenors=OIS_TENORS,
        quotes=_pct([3.630, 3.620, 3.560, 3.470, 3.390, 3.320, 3.240, 3.200, 3.210,
                     3.250, 3.300, 3.400, 3.550, 3.620, 3.700, 3.750, 3.720, 3.650]),
        steps=[(dt.date(2025, 11, 1), 0.0388), (dt.date(2025, 12, 11), 0.0363)],
    ),
]

CPIS: list[CpiIndex] = [
    CpiIndex(ccy="USD", name="USCPI", lag_months=3, interpolated=True,
             tenors=ZC_TENORS,
             quotes=_pct([2.60, 2.50, 2.45, 2.40, 2.40, 2.42, 2.45, 2.47, 2.48]),
             base_level=307.05, annual_growth=0.028),
]

# Three years of published CPI: enough for a 3-month lag, interpolation, and
# seasoned inflation trades started up to two years ago.
CPI_FIRST_MONTH = dt.date(2023, 11, 1)
CPI_LAST_MONTH = dt.date(2026, 10, 1)  # October is published by mid-November

# One year of daily RFR history, ending the business day before valuation.
FIXINGS_FROM = dt.date(2025, 11, 28)


def rfr_fixings(rfr: RfrIndex) -> list[tuple[dt.date, float]]:
    """
    Generate one year of daily fixings, newest first.

    Every weekday is included. A weekday that is a holiday in the index's
    calendar carries a harmless extra fixing, which is safer than a missing one:
    the library looks fixings up by date and a gap is an error.

    Args:
        rfr (RfrIndex): The index whose step history is expanded.

    Returns:
        list[tuple[dt.date, float]]: (date, rate) pairs, newest first.
    """
    out: list[tuple[dt.date, float]] = []
    day = FIXINGS_FROM
    while day < VALUATION_DATE:
        if day.weekday() < 5:
            level = [lvl for start, lvl in rfr.steps if start <= day][-1]
            # Reason: a deterministic +/-1bp wobble so the history does not look
            # like a flat line, while staying reproducible run to run.
            wobble = 0.0001 * math.sin(day.toordinal() * 0.7)
            out.append((day, round(level + wobble, 6)))
        day += dt.timedelta(days=1)
    out.reverse()
    return out


def cpi_history(cpi: CpiIndex) -> list[tuple[dt.date, float]]:
    """
    Generate the published monthly CPI history, oldest first.

    Args:
        cpi (CpiIndex): The index whose history is generated.

    Returns:
        list[tuple[dt.date, float]]: (first day of month, level) pairs.
    """
    out: list[tuple[dt.date, float]] = []
    month = CPI_FIRST_MONTH
    n = 0
    while month <= CPI_LAST_MONTH:
        level = cpi.base_level * (1.0 + cpi.annual_growth) ** (n / 12.0)
        out.append((month, round(level, 3)))
        n += 1
        month = next_month(month)
    return out


@dataclass(frozen=True)
class Trade:
    """
    One swap in the demo book.

    Attributes:
        ccy (str): Currency.
        index (str): Float index name.
        maturity (str | dt.date): Tenor code from the start, or an end date.
        fixed_rate (float): Fixed rate, decimal.
        notional (float): Signed notional: positive receives fixed, negative pays.
        start (str | dt.date | None): None for spot, a tenor for forward start,
            a past date for a seasoned trade.
        kind (str): "IRS" or "ZCIS" (zero-coupon inflation swap).
    """

    ccy: str
    index: str
    maturity: str | dt.date
    fixed_rate: float
    notional: float
    start: str | dt.date | None = None
    kind: str = "IRS"


BOOK: list[Trade] = [
    Trade("USD", "SOFR", "2Y", 0.0310, 100e6),
    Trade("USD", "SOFR", "5Y", 0.0350, -50e6),
    Trade("USD", "SOFR", "10Y", 0.0340, 25e6),
    Trade("USD", "SOFR", "5Y", 0.0345, -20e6, start="1Y"),
    Trade("USD", "SOFR", dt.date(2029, 3, 16), 0.0375, 40e6, start=dt.date(2026, 3, 16)),
]

# Kept out of the book until the add-in is shown to price them correctly.
# The CPI book: five zero-coupon inflation swaps, one of them seasoned (its base
# CPI is already published, so it reads the History sheet).
INFLATION_TRADES: list[Trade] = [
    Trade("USD", "USCPI", "2Y", 0.0255, 50e6, kind="ZCIS"),
    Trade("USD", "USCPI", "5Y", 0.0238, -25e6, kind="ZCIS"),
    Trade("USD", "USCPI", "10Y", 0.0245, 20e6, kind="ZCIS"),
    Trade("USD", "USCPI", "20Y", 0.0250, -10e6, kind="ZCIS"),
    Trade("USD", "USCPI", dt.date(2030, 6, 17), 0.0260, 30e6, start=dt.date(2025, 6, 16),
          kind="ZCIS"),
]

# FRA risk codes are "start x end" in months from today; a bare "3M" is not a FRA code.
FRA_RISK_TENORS = ["0x3", "3x6", "6x9"]
SWAP_RISK_TENORS = ["1Y", "2Y", "3Y", "5Y", "7Y", "10Y", "15Y", "20Y", "30Y"]


# --- SOFR curve shape inputs ---------------------------------------------------

# Every OIS tenor is quoted. The add-in gives the SR3 strip priority: a swap
# maturing between the first priced future's start and the last one's end
# (+14 days) is dropped from the curve (pillar rule 4, OIS only), and the USD
# sheet's Diff column says so. Operator's rule, 2026-12-05.


@dataclass(frozen=True)
class Sr3:
    """
    One 3M SOFR future (CME SR3). Its reference quarter runs from the third
    Wednesday of the contract month to the third Wednesday three months later.

    Attributes:
        code (str): Contract code, month letter + two-digit year, e.g. "H27".
        price (float): Futures price, 100 - rate in percent.
        override_bp (float | None): A quoted convexity (futures rate minus
            forward, bp) to use instead of the computed one; None = compute.
    """

    code: str
    price: float
    override_bp: float | None = None


# One year of quarterly contracts (Z26 to U27, ending 2027-12-15). U26 is already inside its reference quarter
# on the valuation date and is left out: it would need this quarter's fixings.
# Convexity is computed (Ho-Lee, no mean reversion) from a lognormal vol on the
# rate: normal vol = this x the futures rate. Operator's choice, 2026-12-04.
SR3_CONVEXITY_VOL = 0.20

SR3_FUTURES: list[Sr3] = [
    Sr3("Z26", 96.420),
    Sr3("H27", 96.620),
    Sr3("M27", 96.800),
    Sr3("U27", 96.920),
]


@dataclass(frozen=True)
class SpecialDay:
    """
    A fixing date on which SOFR is expected away from its neighbours.

    Attributes:
        fixing (dt.date): The SOFR fixing date (the start of the overnight period).
        jump_bp (float): Excess over the surrounding days, in bp (negative allowed).
        reason (str): Free text.
    """

    fixing: dt.date
    jump_bp: float
    reason: str


def _last_weekday(year: int, month: int) -> dt.date:
    """
    Last US business day of a month (weekends and Memorial Day skipped).

    Args:
        year (int): Year.
        month (int): Month.

    Returns:
        dt.date: Last Monday-to-Friday date of the month.
    """
    day = next_month(dt.date(year, month, 1)) - dt.timedelta(days=1)
    # Reason: Memorial Day is the last Monday of May, so it can be the last
    # weekday of the month -- and it is not a SOFR fixing date (2027-05-31).
    while day.weekday() >= 5 or (month == 5 and day.weekday() == 0 and day.day > 24):
        day -= dt.timedelta(days=1)
    return day


def _special_days() -> list[SpecialDay]:
    """
    Illustrative turn-of-month, quarter and year effects for 13 months.

    Returns:
        list[SpecialDay]: Month ends +3bp, quarter ends +25bp, year ends +100bp.
    """
    out: list[SpecialDay] = []
    for year, month in [(2026, 12)] + [(2027, m) for m in range(1, 13)]:
        day = _last_weekday(year, month)
        if month == 12:
            out.append(SpecialDay(day, 100.0, "Year end"))
        elif month % 3 == 0:
            out.append(SpecialDay(day, 25.0, "Quarter end"))
        else:
            out.append(SpecialDay(day, 3.0, "Month end"))
    return out


SPECIAL_DAYS: list[SpecialDay] = _special_days()

# The dates the overnight curve may step on: each FOMC decision's effective
# date. The Committee announces on the meeting's second day and the Fed's
# implementation note makes the new rates effective the next day, e.g.
# announced 2025-12-10, "effective December 11, 2025" (also 2025-10-29 -> 10-30,
# 2025-09-17 -> 09-18): so decision day + 1.
# Source: federalreserve.gov FOMC calendar, 2026 meetings, and the revised 2027
# schedule of 2026-11-12, which replaces December 7-8, 2027 by November 16-17 and
# makes October 26-27, 2027 a strategy meeting with no policy decision (no step).
# January 25-26, 2028 is the only 2028 meeting published so far; the rest of 2028
# is EXTRAPOLATED from the Fed's usual pattern (fomc_2028_extrapolated below)
# until the Fed publishes it. Operator's request, 2026-12-05.

FED_2026 = "Fed calendar (2026)"
FED_2027 = "Fed revised 2027 schedule (2026-11-12)"
FED_2028 = "Fed calendar (2028, published so far)"


def wednesday(year: int, month: int, nth: int) -> dt.date:
    """
    The nth Wednesday of a month; nth=-1 is the last one.

    Args:
        year (int): Year.
        month (int): Month.
        nth (int): 1 to 4, or -1 for the last Wednesday.

    Returns:
        dt.date: The Wednesday.

    Raises:
        ValueError: If nth is not 1-4 or -1.
    """
    if nth not in (1, 2, 3, 4, -1):
        raise ValueError(f"nth must be 1-4 or -1, not {nth}")
    first = dt.date(year, month, 1)
    first_wed = first + dt.timedelta(days=(2 - first.weekday()) % 7)
    if nth > 0:
        return first_wed + dt.timedelta(weeks=nth - 1)
    last = next_month(first) - dt.timedelta(days=1)
    return last - dt.timedelta(days=(last.weekday() - 2) % 7)


def us_election_day(year: int) -> dt.date:
    """
    US federal Election Day: the Tuesday after the first Monday of November.

    Args:
        year (int): An election year.

    Returns:
        dt.date: Election Day.
    """
    first = dt.date(year, 11, 1)
    first_monday = first + dt.timedelta(days=(0 - first.weekday()) % 7)
    return first_monday + dt.timedelta(days=1)


def fomc_2028_extrapolated() -> list[tuple[dt.date, str, str]]:
    """
    The 2028 FOMC effective dates the Fed has not published yet, from its pattern.

    Each meeting is Tuesday-Wednesday, the decision on the Wednesday, effective
    the next day. The positions are those of 2026-27: March the 3rd Wednesday,
    April and July the last, June the mid-month one (the 10th to the 16th),
    September the 3rd, December the 2nd. In an election year the autumn meeting
    moves to the Wednesday-Thursday after Election Day (November 4-5, 2020;
    November 6-7, 2024), so its decision is a Thursday.

    Returns:
        list[tuple[dt.date, str, str]]: (effective date, label, rule) per meeting.
    """
    june = next(wednesday(2028, 6, n) for n in (2, 3) if 10 <= wednesday(2028, 6, n).day <= 16)
    plan = [
        (wednesday(2028, 3, 3), "Mar", "3rd Wednesday of March"),
        (wednesday(2028, 4, -1), "Apr", "last Wednesday of April"),
        (june, "Jun", "mid-June Wednesday (10th-16th)"),
        (wednesday(2028, 7, -1), "Jul", "last Wednesday of July"),
        (wednesday(2028, 9, 3), "Sep", "3rd Wednesday of September"),
        (us_election_day(2028) + dt.timedelta(days=2), "Nov",
         "Wed-Thu after Election Day (as Nov 2020, Nov 2024)"),
        (wednesday(2028, 12, 2), "Dec", "2nd Wednesday of December"),
    ]
    out = []
    for decision, mon, rule in plan:
        label = f"{mon}-28 FOMC, decision {decision:%a %d %b} (extrapolated)"
        out.append((decision + dt.timedelta(days=1), label, f"Extrapolated: {rule}"))
    return out


FOMC_EFFECTIVE: list[tuple[dt.date, str, str]] = [
    (dt.date(2026, 12, 10), "Dec 8-9, 2026 FOMC", FED_2026),
    (dt.date(2027, 1, 28), "Jan 26-27, 2027 FOMC", FED_2027),
    (dt.date(2027, 3, 18), "Mar 16-17, 2027 FOMC", FED_2027),
    (dt.date(2027, 4, 29), "Apr 27-28, 2027 FOMC", FED_2027),
    (dt.date(2027, 6, 10), "Jun 8-9, 2027 FOMC", FED_2027),
    (dt.date(2027, 7, 29), "Jul 27-28, 2027 FOMC", FED_2027),
    (dt.date(2027, 9, 16), "Sep 14-15, 2027 FOMC", FED_2027),
    (dt.date(2027, 11, 18), "Nov 16-17, 2027 FOMC", FED_2027),
    (dt.date(2028, 1, 27), "Jan 25-26, 2028 FOMC", FED_2028),
    *fomc_2028_extrapolated(),
]
