"""
The SOFR curve inputs: SR3 futures (on the USD sheet, under the OIS quotes),
special days and FOMC dates (on the "SOFR Inputs" sheet).

These are the user inputs that shape the overnight curve between and around
the OIS swap quotes:

* SR3 futures enter ``nxData.OisIndex`` as custom quotes over their exact
  IMM-to-IMM reference quarter, at the futures rate less a convexity adjustment.
* Special days (turn of month, quarter, year, or any date the user names) enter
  as Dirac jumps. The user types the fixing date and the excess in bp; the sheet
  converts that to the add-in's convention (see ``build_special_days``).
* FOMC effective dates enter as step dates: the overnight forward is flat
  between two of them.

Every block carries a check column computed from the stripped curve, so the
sheet shows that what was typed is what the curve does.
"""

from __future__ import annotations

from openpyxl.utils import column_index_from_string, get_column_letter
from openpyxl.worksheet.worksheet import Worksheet

from market_data import FOMC_EFFECTIVE, SPECIAL_DAYS, SR3_CONVEXITY_VOL, SR3_FUTURES
from xlhelpers import (DATE_FMT, HEAD, INPUT, LABEL, PCT_FMT, SECTION, TITLE, nx, put,
                       q)

SHEET = "SOFR Inputs"
FUT_SHEET = "USD"  # the SR3 futures live with the OIS quotes they replace
FUT_TOP = 31       # first futures row on USD, under the SOFR OIS block
FUT_COL = "F"      # futures code column on USD, the OIS tenor column
DAYS_TOP = 6       # first special-day row
SPARE_DAYS = 7     # empty rows left in the special-days table for the user
FOMC_TOP = 6       # first FOMC row

# Month letter -> month, as an Excel array constant for MATCH.
_MONTHS = '{"F","G","H","J","K","M","N","Q","U","V","X","Z"}'


def _third_wednesday(code_ref: str, months_ahead: int) -> str:
    """
    Excel formula for the third Wednesday of a futures contract month.

    Args:
        code_ref (str): Cell holding the contract code, e.g. "H27".
        months_ahead (int): 0 for the contract month, 3 for the quarter's end.

    Returns:
        str: Formula body (with leading ``=``).
    """
    month = f"MATCH(LEFT({code_ref},1),{_MONTHS},0)+{months_ahead}"
    year = f"2000+VALUE(MID({code_ref},2,2))"
    fifteenth = f"DATE({year},{month},15)"
    # Reason: the third Wednesday is the first Wednesday on or after the 15th;
    # WEEKDAY's Sunday=1 numbering puts Wednesday at 4.
    return f"={fifteenth}+MOD(4-WEEKDAY({fifteenth}),7)"


def _model_rate(start: str, end: str) -> str:
    """
    Formula for the curve's compounded SOFR rate over [start, end).

    A single-period SOFR swap's par rate is exactly that compounded rate, which
    is what both an SR3 future and an overnight fixing settle on.

    Args:
        start (str): Start date reference or expression.
        end (str): End date reference or expression.

    Returns:
        str: Formula body for ``nxSwap.CalcFixRate`` (no leading ``=``).
    """
    swap = nx("nxSwap.VanillaInit", "MktParam", q("USD"), start, end, q("SOFR"),
              q("A"), q("MM"), q("A"), q("MM"))
    return nx("nxSwap.CalcFixRate", swap, "MktCurves", 0)


def build_futures(ws: Worksheet, top: int = FUT_TOP, first_col: str = FUT_COL) -> None:
    """
    SR3 futures block: code and price in, convexity computed, forward and check out.

    Convexity follows Ho-Lee with no mean reversion: over the reference quarter
    [S, E] (years from the valuation date, delta = E - S),
    CA = (sigma^2 / delta) * integral_S^E (E t - t^2 / 2) dt
       = (sigma^2 / delta) * (E (E^2 - S^2) / 2 - (E^3 - S^3) / 6),
    roughly 1/2 sigma^2 S E, the classic Eurodollar result. sigma is a normal vol,
    taken as the lognormal vol input times the contract's futures rate. A value
    typed in the Override column (e.g. a Bloomberg quote) replaces it.

    Args:
        ws (Worksheet): The sheet that holds the block (USD).
        top (int): First contract row; the title sits three rows above.
        first_col (str): Column of the contract codes; the block spans eleven columns,
            the last one holding each contract's nxData.Sr3Future object.
    """
    # Reason: the block is placed on another sheet's free area, so every
    # column is named from its first one rather than written as a letter.
    code, price, over, start, end, rate, conv, fwd, model, diff, obj = (
        get_column_letter(column_index_from_string(first_col) + k) for k in range(11))
    vol = f"${model}${top - 3}"
    put(ws, f"{code}{top - 3}", "SR3 futures (3M SOFR, IMM to IMM)", SECTION)
    put(ws, f"{code}{top - 2}", "Forward = futures rate - convexity (Ho-Lee, vol = lognormal "
        "vol x rate). An Override replaces it; a blank price drops the contract.")
    put(ws, f"{conv}{top - 3}", "Vol (lognormal)", LABEL)
    put(ws, vol.replace("$", ""), SR3_CONVEXITY_VOL, INPUT, "0%")
    ws.merge_cells(f"{conv}{top - 3}:{fwd}{top - 3}")
    heads = ["Code", "Price", "Override (bp)", "Start (IMM)", "End (IMM)", "Futures rate",
             "Convexity (bp)", "Forward used", "Model fwd", "Diff (bp)", "SR3 object"]
    for col, head in zip([code, price, over, start, end, rate, conv, fwd, model, diff, obj],
                         heads):
        put(ws, f"{col}{top - 1}", head, HEAD)
    for i, fut in enumerate(SR3_FUTURES):
        r = top + i
        put(ws, f"{code}{r}", fut.code, INPUT)
        put(ws, f"{price}{r}", fut.price, INPUT, "0.000")
        put(ws, f"{over}{r}", fut.override_bp, INPUT, "0.00")
        put(ws, f"{start}{r}", _third_wednesday(f"{code}{r}", 0), fmt=DATE_FMT)
        put(ws, f"{end}{r}", _third_wednesday(f"{code}{r}", 3), fmt=DATE_FMT)
        # Reason: a blank price must leave a zero, which the add-in skips,
        # rather than a 100% rate.
        put(ws, f"{rate}{r}", f'=IF(ISNUMBER({price}{r}),(100-{price}{r})/100,0)', fmt=PCT_FMT)
        # Reason: S and E are year fractions from the valuation date (Act/365),
        # and the Ho-Lee integral has a closed form, so the cell needs no
        # numerical integration.
        # Outer brackets matter: Excel's ^ binds tighter than /, so S^2 must
        # square the whole year fraction, not just the 365.
        s, e = f"(({start}{r}-ValDate)/365)", f"(({end}{r}-ValDate)/365)"
        integral = f"({e}*({e}^2-{s}^2)/2-({e}^3-{s}^3)/6)"
        computed = f"10000*({vol}*{rate}{r})^2/({e}-{s})*{integral}"
        put(ws, f"{conv}{r}", f'=IF({rate}{r}=0,0,IF(ISNUMBER({over}{r}),{over}{r},{computed}))',
            fmt="0.00")
        # Reason: each contract is an object the curve takes in (Futures
        # argument of nxData.OisIndex); the forward shown is the one the object
        # gives the curve, so the sheet and the curve cannot disagree.
        put(ws, f"{obj}{r}", nx("nxData.Sr3Future", f"{code}{r}", f"{price}{r}", f"{conv}{r}"),
            handle=True)
        put(ws, f"{fwd}{r}", "=" + nx("nxData.FutureForward", f"{obj}{r}"), fmt=PCT_FMT)
        put(ws, f"{model}{r}", "=" + _model_rate(f"{start}{r}", f"{end}{r}"), fmt=PCT_FMT)
        put(ws, f"{diff}{r}", f'=IF({fwd}{r}=0,"",({model}{r}-{fwd}{r})*10000)', fmt="0.0000")


def build_special_days(ws: Worksheet) -> None:
    """
    Special-days block: fixing date and jump in, Dirac inputs and check out.

    The add-in applies a Dirac at date D as exp(-rate/365.25) on the discount
    factor from D on, i.e. one calendar day at a continuously compounded rate,
    and ignores its DiracBasis argument. A SOFR fixing accrues from its fixing
    date to the next business day (three days over a weekend), so the sheet
    multiplies the jump by that many days and converts Act/360 to 365.25, and
    books it on the period's end date.

    Args:
        ws (Worksheet): The SOFR Inputs sheet.
    """
    top = DAYS_TOP
    put(ws, f"B{top - 3}", "Special days (turn of month / quarter / year, or any date)", SECTION)
    put(ws, f"B{top - 2}", "Jump = SOFR on that fixing minus the days around it, in bp. "
        "Use the empty rows at the bottom for more dates; clear a row's date to drop it.")
    heads = ["Fixing date", "Jump (bp)", "Reason", "Period end", "Days", "Dirac date",
             "Dirac rate", "Model O/N", "Day before", "Excess (bp)"]
    for col, head in zip("BCDEFGHIJK", heads):
        put(ws, f"{col}{top - 1}", head, HEAD)
    rows = list(SPECIAL_DAYS) + [None] * SPARE_DAYS
    for i, day in enumerate(rows):
        r = top + i
        put(ws, f"B{r}", day.fixing if day else None, INPUT, DATE_FMT)
        put(ws, f"C{r}", day.jump_bp if day else None, INPUT, "0.0")
        put(ws, f"D{r}", day.reason if day else None, INPUT)
        # Reason: the add-in reads a blank date cell as day 0 and keeps it, so an
        # empty row must feed a zero jump (harmless) rather than nothing; the
        # check columns stay blank.
        has = f"ISNUMBER(B{r})"
        nxt = nx("nxDate.AddBizzDays", f"B{r}", q("1USD"))
        put(ws, f"E{r}", f'=IF({has},{nxt},"")', fmt=DATE_FMT)
        put(ws, f"F{r}", f'=IF({has},E{r}-B{r},"")')
        put(ws, f"G{r}", f"=IF({has},E{r},0)", fmt=DATE_FMT + ";;")  # ";;" hides a spare row's zero
        put(ws, f"H{r}", f"=IF({has},N(C{r})/10000*F{r}*365.25/360,0)",
            fmt="0.000000;-0.000000;")
        put(ws, f"I{r}", f'=IF({has},{_model_rate(f"B{r}", f"E{r}")},"")', fmt=PCT_FMT)
        put(ws, f"J{r}", f'=IF({has},{_model_rate(f"WORKDAY(B{r},-1)", f"B{r}")},"")',
            fmt=PCT_FMT)
        put(ws, f"K{r}", f'=IF({has},(I{r}-J{r})*10000,"")', fmt="0.00")


def build_fomc(ws: Worksheet) -> None:
    """
    FOMC block: the dates the overnight forward may step on.

    Args:
        ws (Worksheet): The SOFR Inputs sheet.
    """
    put(ws, "M3", "FOMC effective dates (curve steps)", SECTION)
    put(ws, "M4", "Day after each decision (the Fed's effective date); flat forwards in between. "
        "Source column: published by the Fed, or extrapolated from its usual pattern.")
    put(ws, "P3", "Use FOMC steps", LABEL)
    put(ws, "Q3", True, INPUT)
    put(ws, "P4", "FALSE lets the overnight forward move smoothly between meetings instead.")
    put(ws, f"M{FOMC_TOP - 1}", "Effective", HEAD)
    put(ws, f"N{FOMC_TOP - 1}", "Meeting", HEAD)
    put(ws, f"O{FOMC_TOP - 1}", "Source", HEAD)
    # Reason: some dates are the Fed's, some are extrapolated from its pattern;
    # the sheet says which, so nobody takes a guess for a published date.
    for i, (day, label, source) in enumerate(FOMC_EFFECTIVE):
        put(ws, f"M{FOMC_TOP + i}", day, INPUT, DATE_FMT)
        put(ws, f"N{FOMC_TOP + i}", label, INPUT)
        put(ws, f"O{FOMC_TOP + i}", source)


def ois_call(shape: dict, dirac_rates: str, steps: str | None) -> str:
    """
    The ``nxData.OisIndex`` call for the SOFR curve, from absolute references.

    Shared by the USD sheet's curve build and the special-day risk bumps, which
    differ only in the Dirac rates they pass.

    Args:
        shape (dict): Ranges from ``build_sofr_inputs`` plus ``ois_head`` (the
            first four arguments) and ``fix_rng`` (fixing dates and rates),
            both added by the USD sheet builder.
        dirac_rates (str): The Dirac-rate argument (a range or an array expression).
        steps (str | None): The step-date range, or None for no steps.

    Returns:
        str: Formula body, no leading ``=``.
    """
    # The futures go in as objects (the Futures argument, last); the custom
    # start/end/quote ranges are left for central-bank-date swaps and unused.
    return nx("nxData.OisIndex", *shape["ois_head"], shape["dirac_dates"], dirac_rates,
              q("MM"), steps, shape["fix_rng"], None, None, None, None, None, None, None,
              shape["fut_handles"])


def ois_switch(shape: dict, dirac_rates: str) -> str:
    """
    The SOFR data call behind the FOMC switch.

    A blank step-date cell reaches the library as date 0, not as "no dates", so
    "no steps" is an omitted argument: two calls behind an IF, of which Excel
    evaluates only the one it takes.

    Args:
        shape (dict): As for ``ois_call``.
        dirac_rates (str): The Dirac-rate argument.

    Returns:
        str: Formula body, no leading ``=``.
    """
    return (f"IF({shape['steps_on']},{ois_call(shape, dirac_rates, shape['steps'])},"
            f"{ois_call(shape, dirac_rates, None)})")


STRIP_COL = "Q"   # label column of the strip dates on USD, right of the futures block
STRIP_TOP = FUT_TOP - 3  # on the futures title row and the one below it


def build_strip(ws: Worksheet, starts: str, ends: str, forwards: str) -> tuple[str, str]:
    """
    The SR3 strip's dates: the add-in's pillar rule 4, shown on the sheet.

    A swap maturing from the first priced future's start to the last one's end
    plus 14 days is dropped from the SOFR curve. The USD sheet's OIS rows test
    their maturity against these two cells to say which quotes the rule took
    out. A future with a blank price (forward 0) or a cleared row is not priced
    and does not count; with none priced, both cells are blank.

    Args:
        ws (Worksheet): The USD sheet.
        starts (str): Absolute range of the IMM start dates.
        ends (str): Absolute range of the IMM end dates.
        forwards (str): Absolute range of the forwards used (0 = not priced).

    Returns:
        tuple[str, str]: Absolute addresses of the "from" and "to" cells.
    """
    if not STRIP_COL.isalpha():
        raise ValueError(f"STRIP_COL must be a column letter, not {STRIP_COL!r}")
    val = get_column_letter(column_index_from_string(STRIP_COL) + 1)
    lo, hi = f"{val}{STRIP_TOP}", f"{val}{STRIP_TOP + 1}"
    priced = f'COUNTIFS({forwards},"<>0",{starts},">0")'
    put(ws, f"{STRIP_COL}{STRIP_TOP}", "Strip from", LABEL)
    put(ws, f"{STRIP_COL}{STRIP_TOP + 1}", "Strip to (+14d)", LABEL)
    # Reason: MINIFS/MAXIFS need the _xlfn prefix in the file, or Excel shows #NAME?.
    put(ws, lo, f'=IF({priced}=0,"",_xlfn.MINIFS({starts},{forwards},"<>0",{starts},">0"))',
        fmt=DATE_FMT)
    put(ws, hi, f'=IF({priced}=0,"",_xlfn.MAXIFS({ends},{forwards},"<>0",{ends},">0")+14)',
        fmt=DATE_FMT)
    return f"${val}${STRIP_TOP}", f"${val}${STRIP_TOP + 1}"


def build_sofr_inputs(ws: Worksheet, usd: Worksheet) -> dict[str, str]:
    """
    Fill the SOFR Inputs sheet, and the SR3 futures block on the USD sheet.

    Args:
        ws (Worksheet): The SOFR Inputs sheet.
        usd (Worksheet): The USD sheet, which holds the futures.

    Returns:
        dict[str, str]: Absolute ranges for the ``nxData.OisIndex`` call, keyed by
            argument: dirac_dates, dirac_rates, steps, fut_start, fut_end, fut_quotes,
            fut_handles (the SR3 objects the curve takes in);
            and strip_from / strip_to, the cells holding the futures strip's dates.
    """
    put(ws, "B1", "SOFR curve inputs - special days, FOMC (illustrative)", TITLE)
    build_futures(usd)
    build_special_days(ws)
    build_fomc(ws)
    for col, width in {"B": 12, "C": 10, "D": 15, "E": 12, "F": 11, "G": 12, "H": 14,
                       "I": 14, "J": 11, "K": 11, "M": 12, "N": 26,
                       "O": 44, "P": 16, "Q": 8}.items():
        ws.column_dimensions[col].width = width

    sheet = f"'{SHEET}'"
    f_last = FUT_TOP + len(SR3_FUTURES) - 1
    # Start, end and forward used: the 4th, 5th and 8th columns of the block.
    start, end, fwd, obj = (get_column_letter(column_index_from_string(FUT_COL) + k)
                            for k in (3, 4, 7, 10))
    strip_from, strip_to = build_strip(
        usd, f"${start}${FUT_TOP}:${start}${f_last}", f"${end}${FUT_TOP}:${end}${f_last}",
        f"${fwd}${FUT_TOP}:${fwd}${f_last}")
    d_last = DAYS_TOP + len(SPECIAL_DAYS) + SPARE_DAYS - 1
    s_last = FOMC_TOP + len(FOMC_EFFECTIVE) - 1
    return {
        "dirac_dates": f"{sheet}!$G${DAYS_TOP}:$G${d_last}",
        "dirac_rates": f"{sheet}!$H${DAYS_TOP}:$H${d_last}",
        "days_top": DAYS_TOP,
        "days_rows": len(SPECIAL_DAYS) + SPARE_DAYS,
        "steps": f"{sheet}!$M${FOMC_TOP}:$M${s_last}",
        "steps_on": f"{sheet}!$Q$3",
        "fut_start": f"{FUT_SHEET}!${start}${FUT_TOP}:${start}${f_last}",
        "fut_end": f"{FUT_SHEET}!${end}${FUT_TOP}:${end}${f_last}",
        "fut_quotes": f"{FUT_SHEET}!${fwd}${FUT_TOP}:${fwd}${f_last}",
        "fut_handles": f"{FUT_SHEET}!${obj}${FUT_TOP}:${obj}${f_last}",
        "strip_from": f"{FUT_SHEET}!{strip_from}",
        "strip_to": f"{FUT_SHEET}!{strip_to}",
    }
