"""
Inflation risk: the CPI book's DV01 to each US CPI zero-coupon quote.

Bump-and-reprice, like the special-day risk: for each CPI quote, bump that quote
alone by a small amount (an input, 0.01bp by default), rebuild the CPI curve on
the same SOFR discount curve, and revalue the CPI book. The PV change is scaled
to 1bp (x100 for 0.01bp): a small bump measures the first-order risk without the
convexity a full 1bp bump would pick up (operator's convention, 2026-12-04).

* DV01 = (CPI book PV bumped - CPI book PV base) / bump, per 1bp.
* Notional = the receive-fixed zero-coupon inflation swap at that tenor with the
  same DV01 to the same bump (USD mm). It is measured on the bump itself -- the
  move in that swap's par rate times its PV01 -- so it is exact for the hedge.

The bumped curve set keeps the base SOFR discount curve, so this is pure CPI
risk; the CPI book's SOFR risk sits in the bucketed table above.
"""

from __future__ import annotations

from openpyxl.worksheet.formula import ArrayFormula
from openpyxl.worksheet.worksheet import Worksheet

from xlhelpers import HEAD, LABEL, NOTE, PCT_FMT, SECTION, TOTAL, nx, put, q, style_cell

_HEADS = ["Tenor", "Quote", "CPI PV bumped", "DV01 (per bp)", "ZC par base", "ZC par bumped",
          "Par move /bp", "PV01 1mm ZC", "Equiv. rec. (USD mm)", "", "CPI data*",
          "CPI index*", "USD indexes*", "Curves*", "ZC swap 1mm"]


def build_inflation_risk(ws: Worksheet, top: int, shape: dict, bump_cell: str) -> int:
    """
    Fill the inflation-risk block on the Risk sheet.

    Args:
        ws (Worksheet): The Risk sheet.
        top (int): Row of the block's title.
        shape (dict): Curve references; uses ``shape["cpi"]`` from ``build_usd``.
        bump_cell (str): Absolute reference of the shared bump input, in bp.

    Returns:
        int: The first free row below the block.
    """
    cpi = shape["cpi"]
    quotes = cpi["quotes"]
    put(ws, f"B{top}", "Inflation risk - each US CPI zero-coupon quote bumped, scaled to 1bp",
        SECTION)
    put(ws, f"B{top + 1}", "Each row rebuilds the CPI curve with only that quote bumped, on the "
        "same SOFR discount curve, revalues the CPI book, and scales the change to 1bp "
        "(a small bump avoids convexity). Columns marked * are the bumped curve.", NOTE)
    head = top + 2
    for j, text in enumerate(_HEADS):
        if text:
            put(ws, f"{chr(ord('B') + j)}{head}", text, HEAD)

    first = head + 1
    for i in range(cpi["rows"]):
        r = first + i
        u = cpi["first"] + i  # the matching quote row on the USD sheet
        put(ws, f"B{r}", f"=USD!$M${u}", LABEL)
        put(ws, f"C{r}", f"=USD!$N${u}", fmt=PCT_FMT)

        # Reason: the bumped quote vector is the whole quote column plus 1bp on
        # this row only -- an array expression, so the cell is a single-cell
        # array formula, which evaluates it as an array in every Excel version.
        bump = f"{quotes}+(ROW({quotes})=ROW(USD!$N${u}))*{bump_cell}/10000"
        data = nx("nxData.InflationIndex", cpi["param"], cpi["lag"], cpi["freq"], cpi["interp"],
                  cpi["tenors"], bump, cpi["published"])
        ws[f"L{r}"] = ArrayFormula(f"L{r}", "=" + data)
        style_cell(ws[f"L{r}"], None, handle=True)
        chain = [
            ("M", nx("nxStrip.BuildInflationIndex", cpi["discount"], f"L{r}", cpi["seasonality"])),
            # Reason: ZC swaps read only the CPI index and the discount curve,
            # so the bumped set needs no SOFR index; discount is the base one,
            # so only CPI moves.
            ("N", nx("nxStrip.BuildCcyIndexes", cpi["discount"], f"M{r}")),
            ("O", nx("nxStrip.BuildGlobalIndex", f"N{r}")),
            # A 1mm receive-fixed ZC inflation swap at this tenor, spot start.
            ("P", nx("nxSwap.VanillaInit", "MktParam", q("USD"), q("0D"), f"B{r}", q("USCPI"),
                     q("Z"), q("Z"), q("Z"), q("Z"), None, None, 0, 1000000)),
        ]
        for col, formula in chain:
            put(ws, f"{col}{r}", formula, handle=True)

        pv = nx("nxWallet.Amounts", nx("nxPortfolio.CalcPv", "CPIBook", f"O{r}", "ValDate"))
        put(ws, f"D{r}", f"=INDEX({pv},1)", fmt="#,##0")
        put(ws, f"E{r}", f"=(D{r}-CPIBookPV)/{bump_cell}", fmt="#,##0.00")
        put(ws, f"F{r}", "=" + nx("nxSwap.CalcFixRate", f"P{r}", "MktCurves", 0), fmt=PCT_FMT)
        put(ws, f"G{r}", "=" + nx("nxSwap.CalcFixRate", f"P{r}", f"O{r}", 0), fmt=PCT_FMT)
        put(ws, f"H{r}", f"=(G{r}-F{r})*10000/{bump_cell}", fmt="0.0000")
        put(ws, f"I{r}", "=" + nx("nxSwap.CalcPV01", f"P{r}", "MktCurves", 0), fmt="#,##0.00")
        # Reason: a receive-fixed ZC swap loses its PV01 per bp its par rate
        # rises, so its DV01 to this bump is -(move) x PV01 per mm.
        put(ws, f"J{r}", f"=E{r}/(-H{r}*I{r})", fmt="#,##0.0")

    last = first + cpi["rows"] - 1
    put(ws, f"D{last + 2}", "Total", LABEL)
    put(ws, f"E{last + 2}", f"=SUM(E{first}:E{last})", TOTAL, "#,##0.00")
    return last + 5
