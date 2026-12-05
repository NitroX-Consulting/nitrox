"""Tests for the SR3 futures block living on the USD sheet of the demo workbook."""

from __future__ import annotations

import sys
from pathlib import Path

import pytest
from openpyxl import Workbook, load_workbook

DEMO = Path(__file__).resolve().parents[3] / "examples" / "excel" / "rfr_demo"
sys.path.insert(0, str(DEMO))

from build_workbook import build  # noqa: E402
from market_data import SR3_FUTURES  # noqa: E402
from sheet_sofr_inputs import FUT_TOP, build_futures  # noqa: E402

LAST = FUT_TOP + len(SR3_FUTURES) - 1


@pytest.fixture(scope="module")
def wb(tmp_path_factory):
    """
    Build the whole workbook once and reopen it.

    Returns:
        Workbook: The saved workbook.
    """
    path = tmp_path_factory.mktemp("wb") / "demo.xlsx"
    build(path)
    return load_workbook(path)


def test_futures_sit_on_usd_under_the_ois_quotes(wb):
    """The block is on USD from column F, below the SOFR OIS repricing check."""
    usd = wb["USD"]
    assert usd[f"F{FUT_TOP - 3}"].value == "SR3 futures (3M SOFR, IMM to IMM)"
    assert usd[f"F{FUT_TOP}"].value == SR3_FUTURES[0].code
    assert usd[f"F{LAST}"].value == SR3_FUTURES[-1].code
    # The OIS block above must end before the futures title.
    assert usd[f"I{FUT_TOP - 4}"].value is None
    assert usd[f"N{FUT_TOP - 3}"].value == pytest.approx(0.2)


def test_sofr_inputs_no_longer_holds_futures(wb):
    """Edge: SOFR Inputs keeps only special days and FOMC dates."""
    inputs = wb["SOFR Inputs"]
    texts = [c.value for row in inputs.iter_rows() for c in row if isinstance(c.value, str)]
    assert not any("SR3" in t for t in texts)


def test_curve_build_reads_the_futures_as_objects(wb):
    """nxData.OisIndex takes the SR3 objects (column P) as its last argument."""
    data = wb["USD"]["C22"].value
    assert data.count(f"USD!$P${FUT_TOP}:$P${LAST}))") == 1  # the switch's "steps" call
    assert data.count(f"USD!$P${FUT_TOP}:$P${LAST})") == 2  # and its "no steps" call
    for col in "IJM":  # the old three ranges are no longer passed
        assert f"USD!${col}${FUT_TOP}:${col}${LAST}" not in data
    assert "'SOFR Inputs'!$E$" not in data


def test_each_future_is_an_object(wb):
    """Each row creates its SR3 object, and the forward shown is the object's."""
    usd = wb["USD"]
    assert usd[f"P{FUT_TOP - 1}"].value == "SR3 object"
    for r in range(FUT_TOP, LAST + 1):
        assert usd[f"P{r}"].value == f"=_xll.nxData.Sr3Future(F{r},G{r},L{r})"
        assert usd[f"M{r}"].value == f"=_xll.nxData.FutureForward(P{r})"
    assert usd[f"P{LAST + 1}"].value is None


def test_convexity_reads_the_vol_on_its_own_sheet():
    """Moved anywhere, the convexity formula reads the vol cell of its own block."""
    ws = Workbook().active
    build_futures(ws, top=10, first_col="C")
    assert ws["C7"].value.startswith("SR3 futures")
    assert "$K$7*" in ws["I10"].value
    assert ws["K7"].value == pytest.approx(0.2)


def test_bad_first_column_fails():
    """Failure: a column that is not a letter is refused."""
    with pytest.raises(ValueError):
        build_futures(Workbook().active, first_col="1")


def test_four_futures_z26_to_u27(wb):
    """Z26..U27 only, one SR3 object each; every OIS tenor stays quoted."""
    assert [f.code for f in SR3_FUTURES] == ["Z26", "H27", "M27", "U27"]
    usd = wb["USD"]
    assert usd[f"P{LAST}"].value == f"=_xll.nxData.Sr3Future(F{LAST},G{LAST},L{LAST})"
    quotes = {usd[f"F{r}"].value: usd[f"G{r}"].value for r in range(8, 26)}
    # Pillar rule 4 drops 1M..1Y in the add-in; the sheet no longer blanks them.
    assert quotes["1Y"] == pytest.approx(0.0332)
    assert quotes["18M"] == pytest.approx(0.0324)
    assert quotes["2Y"] == pytest.approx(0.0320)
    assert usd[f"F{LAST + 1}"].value is None
