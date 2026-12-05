"""
The "OIS Graph" sheet: the SOFR curve's overnight forwards for the next 18 months.

One row per USD business day from the valuation date: a one-period SOFR swap
from that fixing date to the next business day. Its par rate is the curve's
overnight forward for that fixing, the same formula as the SOFR Inputs sheet's
"Model O/N" check. The chart draws them as a step function: flat between FOMC
dates and over weekends, with a spike on each special day (turn of month,
quarter, year). Eighteen months runs past the end of the SR3 strip (2027-12-15),
so the chart also shows how the OIS-quoted section takes over from the futures.
"""

from __future__ import annotations

import math

from openpyxl.chart import LineChart, Reference
from openpyxl.chart.axis import DateAxis
from openpyxl.chart.shapes import GraphicalProperties
from openpyxl.drawing.line import LineProperties
from openpyxl.worksheet.worksheet import Worksheet

from market_data import RFRS
from sheet_sofr_inputs import SHEET, _model_rate
from xlhelpers import DATE_FMT, HEAD, LABEL, NOTE, PCT_FMT, SECTION, TITLE, nx, put, q

# Reason: 378 business days on the add-in's USD calendar (Good Friday included)
# from 2026-11-30 make the last swap end on 2028-05-30, 18 months out: its
# fixing is 2028-05-26, the Friday before Memorial Day. Checked in Excel.
N_SWAPS = 378
TOP = 8            # first swap row
STEP_COL = "J"     # chart data: date, step rate, special-day rate (two rows a swap)
_RED = "C00000"
_BLUE = "0070C0"


def _special_lookup(shape: dict, date_ref: str) -> str:
    """
    Formula for the special-day reason of a fixing date, "" when it is not one.

    Args:
        shape (dict): Ranges from ``build_sofr_inputs`` (needs days_top, days_rows).
        date_ref (str): Cell holding the fixing date.

    Returns:
        str: Formula body with leading ``=``.
    """
    first, last = shape["days_top"], shape["days_top"] + shape["days_rows"] - 1
    dates = f"'{SHEET}'!$B${first}:$B${last}"
    reasons = f"'{SHEET}'!$D${first}:$D${last}"
    hit = f"MATCH({date_ref},{dates},0)"
    # Reason: a user-added special day may have no reason typed; INDEX of a
    # blank cell returns 0, so the row says "special" instead.
    return (f'=IF(ISNUMBER({hit}),IF(INDEX({reasons},{hit})="","special",'
            f'INDEX({reasons},{hit})),"")')


def _y_floor() -> float:
    """
    The rate axis floor: the lowest SOFR quote less 0.5%, down to a 0.25% step.

    Excel starts a rate axis at 0% whenever the lowest point is under 5/6 of the
    highest, which flattens a 3bp month-end spike to nothing; a floor near the
    curve keeps the spikes visible. It is set at build time from the quotes.

    Returns:
        float: The floor, as a decimal rate.
    """
    rfr = RFRS[0]
    low = min([rfr.overnight, *[x for x in rfr.quotes if x]]) - 0.005
    return max(0.0, math.floor(low / 0.0025) * 0.0025)


def _chart(ws: Worksheet, step_first: int, step_last: int) -> LineChart:
    """
    Step line of the overnight forwards with a red marker on each special day.

    A line chart on a date axis with two points per swap, (fixing, rate) and
    (next business day, rate): consecutive points on the same date draw the
    vertical jump, so the line is a true step function, and the date axis ticks
    calendar months.

    Args:
        ws (Worksheet): The OIS Graph sheet.
        step_first (int): First row of the chart data.
        step_last (int): Last row of the chart data.

    Returns:
        LineChart: The chart, not yet placed.
    """
    chart = LineChart()
    chart.title = "SOFR overnight forward - 18 months of O/N swaps"
    chart.height, chart.width = 12, 26
    # Reason: the chart data stays plotted even if someone hides its columns.
    chart.visible_cells_only = False
    chart.legend.position = "r"  # at the bottom or top it covers labels or title

    col = ord(STEP_COL) - ord("A") + 1
    # Series names come from the chart data's headers: O/N forward, Special day.
    for offset in (1, 2):
        chart.add_data(Reference(ws, min_col=col + offset, min_row=step_first - 1,
                                 max_row=step_last), titles_from_data=True)
    chart.set_categories(Reference(ws, min_col=col, min_row=step_first, max_row=step_last))
    step, spike = chart.series
    step.marker.symbol = "none"
    step.smooth = False
    step.graphicalProperties.line.solidFill = _BLUE
    step.graphicalProperties.line.width = 15875  # 1.25pt in EMU
    spike.marker.symbol = "circle"
    spike.marker.size = 6
    spike.marker.graphicalProperties.solidFill = _RED
    spike.marker.graphicalProperties.line.solidFill = _RED
    spike.graphicalProperties.line.noFill = True
    spike.smooth = False

    chart.x_axis = DateAxis(crossAx=100)
    chart.x_axis.number_format = "mmm-yy"
    chart.x_axis.majorTimeUnit = "months"
    chart.x_axis.majorUnit = 1
    chart.x_axis.baseTimeUnit = "days"
    # Reason: openpyxl 3.1 writes axes as deleted unless told otherwise.
    chart.x_axis.delete = False
    chart.y_axis.delete = False
    chart.y_axis.crossAx = 500
    chart.y_axis.number_format = "0.00%"
    chart.y_axis.scaling.min = _y_floor()
    chart.y_axis.majorGridlines.spPr = GraphicalProperties(ln=LineProperties(solidFill="D9D9D9"))
    return chart


def build_ois_graph(ws: Worksheet, shape: dict) -> int:
    """
    Fill the OIS Graph sheet: 18 months of overnight SOFR swaps and their chart.

    Args:
        ws (Worksheet): The sheet.
        shape (dict): Ranges from ``build_sofr_inputs`` (needs days_top, days_rows).

    Returns:
        int: The last swap row.

    Raises:
        KeyError: If ``shape`` lacks the special-day range keys.
    """
    missing = {"days_top", "days_rows"} - shape.keys()
    if missing:
        raise KeyError(f"shape lacks {sorted(missing)}")
    first, last = TOP, TOP + N_SWAPS - 1

    put(ws, "B1", "OIS Graph - 18 months of overnight SOFR swaps", TITLE)
    put(ws, "B3", "Start (valuation date)", LABEL)
    put(ws, "C3", "=ValDate", fmt=DATE_FMT)
    put(ws, "B4", "Last fixing", LABEL)
    put(ws, "C4", f"=C{last}", fmt=DATE_FMT)
    put(ws, "B5", f"{N_SWAPS} one-business-day SOFR swaps from the valuation date. Each par "
        "rate is the curve's overnight forward for that fixing: flat between FOMC dates, "
        "a spike on each special day of the SOFR Inputs sheet.", NOTE)

    heads = ["#", "Fixing date", "Next bus. day", "Days", "O/N rate", "vs prev (bp)",
             "Special day"]
    for col, head in zip("BCDEFGH", heads):
        put(ws, f"{col}{first - 1}", head, HEAD)
    put(ws, f"{STEP_COL}{first - 2}", "Chart data", SECTION)
    for col, head in zip("JKL", ["Step date", "O/N forward", "Special day"]):
        put(ws, f"{col}{first - 1}", head, HEAD)

    for i in range(N_SWAPS):
        r = first + i
        put(ws, f"B{r}", i + 1)
        # Reason: each swap starts where the previous one ended, so the USD
        # holiday calendar (nxDate.AddBizzDays) sets the dates, not WORKDAY.
        put(ws, f"C{r}", "=C3" if i == 0 else f"=D{r - 1}", fmt=DATE_FMT)
        put(ws, f"D{r}", nx("nxDate.AddBizzDays", f"C{r}", q("1USD")), fmt=DATE_FMT)
        put(ws, f"E{r}", f"=D{r}-C{r}")
        put(ws, f"F{r}", "=" + _model_rate(f"C{r}", f"D{r}"), fmt=PCT_FMT)
        # Errors come back as text, so test with ISNUMBER.
        delta = "" if i == 0 else \
            f'=IF(AND(ISNUMBER(F{r}),ISNUMBER(F{r - 1})),(F{r}-F{r - 1})*10000,"")'
        put(ws, f"G{r}", delta or None, fmt="0.00")
        put(ws, f"H{r}", _special_lookup(shape, f"C{r}"))

    # Step line: two points per swap, at its start and at its end, same rate.
    step_first = first
    for i in range(N_SWAPS):
        r = first + i
        for k, date_col in enumerate("CD"):
            s = step_first + 2 * i + k
            put(ws, f"J{s}", f"={date_col}{r}", fmt=DATE_FMT)
            put(ws, f"K{s}", f"=F{r}", fmt=PCT_FMT)
        # The marker sits at the start of a special day's step; #N/A is what a
        # chart skips, so every other point draws nothing.
        put(ws, f"L{step_first + 2 * i}", f'=IF(H{r}="",NA(),F{r})', fmt=PCT_FMT)
        put(ws, f"L{step_first + 2 * i + 1}", "=NA()")
    step_last = step_first + 2 * N_SWAPS - 1

    ws.add_chart(_chart(ws, step_first, step_last), "N3")

    for col, width in {"A": 2, "B": 20, "C": 12, "D": 13, "E": 6, "F": 11, "G": 11,
                       "H": 16, "I": 3, "J": 11, "K": 11, "L": 12, "M": 3}.items():
        ws.column_dimensions[col].width = width
    return last
