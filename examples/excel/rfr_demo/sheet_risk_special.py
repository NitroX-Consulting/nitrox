"""
Special-day risk: the book's DV01 to each special-day jump, and its notional.

The add-in has no risk function for a Dirac jump, so this is bump-and-reprice:
for each special day, bump that day's jump alone by the shared small bump (0.01bp
by default), rebuild the SOFR curve from the same quotes (it re-fits, so every OIS
quote and future still reprices), revalue the book, and scale back to 1bp --
first-order, the house convention for every sensitivity.

* DV01 = (book PV bumped - book PV base) / bump, per 1bp.
* Notional = the receive-fixed notional (USD mm) of a SOFR swap over exactly
  that fixing's period which has the same DV01 to the same bump. It is measured
  on the bump itself -- the move in that period's rate times its PV01 -- so it
  carries the re-fit, the same way the Risk sheet's equivalent notionals do.
"""

from __future__ import annotations

from openpyxl.worksheet.formula import ArrayFormula
from openpyxl.worksheet.worksheet import Worksheet

from sheet_sofr_inputs import SHEET, ois_switch
from xlhelpers import (DATE_FMT, HEAD, LABEL, NOTE, PCT_FMT, SECTION, nx, put, q,
                       style_cell)

_HEADS = ["Fixing date", "Jump (bp)", "Book PV bumped", "DV01 (per bp)", "O/N rate base",
          "O/N rate bumped", "O/N move /bp", "PV01 1mm O/N", "Equiv. rec. (USD mm)",
          "", "SOFR data*", "Shape*", "Discount*", "SOFR index*", "USD indexes*",
          "Curves*", "O/N swap 1mm"]


def build_special_day_risk(ws: Worksheet, top: int, shape: dict, bump_cell: str) -> int:
    """
    Fill the special-day risk block on the Risk sheet.

    Args:
        ws (Worksheet): The Risk sheet.
        top (int): Row of the block's title.
        shape (dict): SOFR curve ranges from ``build_sofr_inputs``/``build_usd``.
        bump_cell (str): Absolute reference of the shared bump input, in bp.

    Returns:
        int: The first free row below the block.
    """
    src = f"'{SHEET}'"
    rates = shape["dirac_rates"]
    put(ws, f"B{top}", "Special-day risk - each jump bumped, quotes held, scaled to 1bp",
        SECTION)
    put(ws, f"B{top + 1}", "Each row rebuilds the SOFR curve with only that day's jump bumped "
        "(the curve re-fits, so every quote still reprices), revalues the book and scales the "
        "change to 1bp. Columns marked * are the bumped curve.", NOTE)
    head = top + 2
    for j, text in enumerate(_HEADS):
        if text:
            put(ws, f"{chr(ord('B') + j)}{head}", text, HEAD)

    first = head + 1
    for i in range(shape["days_rows"]):
        r = first + i
        s = shape["days_top"] + i  # the matching row on SOFR Inputs
        has = f"ISNUMBER({src}!$B${s})"
        put(ws, f"B{r}", f"=IF({has},{src}!$B${s},\"\")", LABEL, DATE_FMT)
        put(ws, f"C{r}", f"=IF({has},{src}!$C${s},\"\")", fmt="0.0")

        # Reason: the bumped Dirac-rate vector is the whole column plus one
        # basis point on this row only, in the add-in's convention (x days to
        # the next business day x 365.25/360, as the SOFR Inputs sheet does).
        # It is an array expression, so the cell is a single-cell array formula:
        # that evaluates it as an array in every Excel version.
        bump = (f"{rates}+(ROW({rates})=ROW({src}!$H${s}))"
                f"*({src}!$F${s}*365.25/360*{bump_cell}/10000)")
        ws[f"L{r}"] = ArrayFormula(f"L{r}", f"=IF({has},{ois_switch(shape, bump)},\"\")")
        style_cell(ws[f"L{r}"], None, handle=True)
        chain = [
            ("M", nx("nxStrip.BuildOisShape", f"L{r}", "ValDate", None, q("m"))),
            ("N", nx("nxStrip.BuildLocalDiscount", f"M{r}", "USD!$U$8:$U$9", "USD!$V$8:$V$9",
                     "USD!$V$5", "USD!$V$6")),
            ("O", nx("nxStrip.BuildOisIndex", f"N{r}", f"M{r}", f"L{r}")),
            ("P", nx("nxStrip.BuildCcyIndexes", f"N{r}", f"O{r}")),
            ("Q", nx("nxStrip.BuildGlobalIndex", f"P{r}")),
            # A 1mm receive-fixed SOFR swap over exactly this fixing's period.
            ("R", nx("nxSwap.VanillaInit", "MktParam", q("USD"), f"{src}!$B${s}",
                     f"{src}!$E${s}", q("SOFR"), q("A"), q("MM"), q("A"), q("MM"), None,
                     None, 0, 1000000)),
        ]
        for col, formula in chain:
            put(ws, f"{col}{r}", f"=IF({has},{formula},\"\")", handle=True)

        pv = nx("nxWallet.Amounts", nx("nxPortfolio.CalcPv", "Book", f"Q{r}", "ValDate"))
        put(ws, f"D{r}", f"=IF({has},INDEX({pv},1),\"\")", fmt="#,##0")
        put(ws, f"E{r}", f"=IF({has},(D{r}-BookPV)/{bump_cell},\"\")", fmt="#,##0.00")
        put(ws, f"F{r}", f"=IF({has},{nx('nxSwap.CalcFixRate', f'R{r}', 'MktCurves', 0)},\"\")",
            fmt=PCT_FMT)
        put(ws, f"G{r}", f"=IF({has},{nx('nxSwap.CalcFixRate', f'R{r}', f'Q{r}', 0)},\"\")",
            fmt=PCT_FMT)
        put(ws, f"H{r}", f"=IF({has},(G{r}-F{r})*10000/{bump_cell},\"\")", fmt="0.000")
        put(ws, f"I{r}", f"=IF({has},{nx('nxSwap.CalcPV01', f'R{r}', 'MktCurves', 0)},\"\")",
            fmt="#,##0.00")
        # Reason: a receive-fixed swap loses its PV01 per bp its rate rises, so
        # its DV01 to this bump is -(move) x PV01 per mm; the book's DV01 over
        # that gives the equivalent receive-fixed notional (+ receive, - pay).
        put(ws, f"J{r}", f"=IF({has},E{r}/(-H{r}*I{r}),\"\")", fmt="#,##0.0")

    last = first + shape["days_rows"] - 1
    put(ws, f"D{last + 2}", "Total", LABEL)
    put(ws, f"E{last + 2}", f"=SUM(E{first}:E{last})", None, "#,##0.00")
    style_cell(ws[f"E{last + 2}"], None)
    for col, width in {"D": 16, "F": 15, "G": 20, "H": 15, "I": 14, "J": 20, "K": 2, "L": 18,
                       "M": 16, "N": 18, "O": 16, "P": 18, "Q": 16, "R": 16}.items():
        ws.column_dimensions[col].width = width
    return last + 5
