"""Tests for the SR3 strip priority on the USD sheet (pillar rule 4, no Excel)."""

from __future__ import annotations

import sys
from pathlib import Path

import pytest
from openpyxl import Workbook, load_workbook

DEMO = Path(__file__).resolve().parents[3] / "examples" / "excel" / "rfr_demo"
sys.path.insert(0, str(DEMO))

from build_workbook import build  # noqa: E402
from market_data import RFRS, SR3_FUTURES  # noqa: E402
from sheet_sofr_inputs import FUT_TOP, STRIP_TOP, build_strip  # noqa: E402

LAST = FUT_TOP + len(SR3_FUTURES) - 1

OIS_FIRST = 8


@pytest.fixture(scope="module")
def usd(tmp_path_factory):
    """
    Build the whole workbook once and reopen its USD sheet.

    Returns:
        Worksheet: The USD sheet as saved.
    """
    path = tmp_path_factory.mktemp("wb") / "demo.xlsx"
    build(path)
    return load_workbook(path)["USD"]


def test_every_ois_tenor_is_quoted(usd):
    """No quote is blanked by hand any more: the add-in's rule drops them."""
    rfr = RFRS[0]
    for i, quote in enumerate(rfr.quotes):
        assert usd[f"G{OIS_FIRST + i}"].value == pytest.approx(quote), rfr.tenors[i]


def test_diff_says_dropped_inside_the_strip(usd):
    """The Diff column tests the maturity against the strip cells."""
    formula = usd[f"J{OIS_FIRST + 2}"].value
    assert '"dropped: futures"' in formula
    assert f"H{OIS_FIRST + 2}>=USD!$R${STRIP_TOP}" in formula
    assert f"H{OIS_FIRST + 2}<=USD!$R${STRIP_TOP + 1}" in formula


def test_strip_cells_follow_priced_futures(usd):
    """From the first priced start to the last priced end + 14 days."""
    lo, hi = usd[f"R{STRIP_TOP}"].value, usd[f"R{STRIP_TOP + 1}"].value
    fwd = f"$M${FUT_TOP}:$M${LAST}"
    assert f'_xlfn.MINIFS($I${FUT_TOP}:$I${LAST},{fwd},"<>0"' in lo
    assert f'_xlfn.MAXIFS($J${FUT_TOP}:$J${LAST},{fwd},"<>0"' in hi and hi.endswith("+14)")
    assert usd[f"Q{STRIP_TOP}"].value == "Strip from"


def test_no_priced_future_leaves_the_strip_blank():
    """Edge: with nothing priced both cells read "" so no row says dropped."""
    ws = Workbook().active
    lo, hi = build_strip(ws, "$I$1:$I$2", "$J$1:$J$2", "$M$1:$M$2")
    for cell in (lo, hi):
        formula = ws[cell.replace("$", "")].value
        assert formula.startswith('=IF(COUNTIFS($M$1:$M$2,"<>0",')
        assert ')=0,"",' in formula


def test_bad_strip_column_fails(monkeypatch):
    """Failure: a strip column that is not a letter is refused."""
    import sheet_sofr_inputs

    monkeypatch.setattr(sheet_sofr_inputs, "STRIP_COL", "1")
    with pytest.raises(ValueError):
        sheet_sofr_inputs.build_strip(Workbook().active, "$I$1", "$J$1", "$M$1")
