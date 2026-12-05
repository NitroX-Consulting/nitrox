"""Tests for the OIS Graph sheet of the USD demo workbook (formulas and chart, no Excel)."""

from __future__ import annotations

import sys
from pathlib import Path

import pytest
from openpyxl import Workbook, load_workbook

# Reason: the demo scripts use flat imports (``from market_data import ...``),
# so their folder goes on the path the way ``python build_workbook.py`` has it.
DEMO = Path(__file__).resolve().parents[3] / "examples" / "excel" / "rfr_demo"
sys.path.insert(0, str(DEMO))

from build_workbook import build  # noqa: E402
from sheet_ois_graph import N_SWAPS, TOP, build_ois_graph  # noqa: E402
from sheet_sofr_inputs import DAYS_TOP  # noqa: E402

SHAPE = {"days_top": DAYS_TOP, "days_rows": 12}


@pytest.fixture(scope="module")
def graph(tmp_path_factory):
    """
    Build the whole workbook once and reopen its OIS Graph sheet.

    Returns:
        Worksheet: The OIS Graph sheet as saved.
    """
    path = tmp_path_factory.mktemp("wb") / "demo.xlsx"
    build(path)
    return load_workbook(path)["OIS Graph"]


def test_sheet_is_in_the_workbook_after_risk(tmp_path):
    """The rebuilt workbook ends with the OIS Graph sheet."""
    path = tmp_path / "demo.xlsx"
    build(path)
    assert load_workbook(path).sheetnames[-2:] == ["Risk", "OIS Graph"]


def test_18_months_of_chained_overnight_swaps_from_valdate(graph):
    """First fixing is the valuation date; each swap starts where the last ended."""
    last = TOP + N_SWAPS - 1
    assert N_SWAPS == 378
    assert graph["C3"].value == "=ValDate"
    assert graph[f"C{TOP}"].value == "=C3"
    assert graph[f"C{TOP + 1}"].value == f"=D{TOP}"
    assert graph[f"C{last}"].value == f"=D{last - 1}"
    assert graph[f"B{last}"].value == N_SWAPS
    assert graph[f"B{last + 1}"].value is None
    assert "nxDate.AddBizzDays" in graph[f"D{TOP}"].value
    assert "nxSwap.CalcFixRate" in graph[f"F{last}"].value


def test_step_data_has_two_points_per_swap(graph):
    """Each swap contributes (start, rate) and (end, rate): a step, not a slope."""
    r = TOP + 5
    s = TOP + 2 * 5
    assert graph[f"J{s}"].value == f"=C{r}"
    assert graph[f"J{s + 1}"].value == f"=D{r}"
    assert graph[f"K{s}"].value == graph[f"K{s + 1}"].value == f"=F{r}"
    assert graph[f"J{TOP + 2 * N_SWAPS}"].value is None


def test_chart_series_cover_the_step_data(graph):
    """Two series on the dates of the step data: the step line and special-day markers."""
    chart = graph._charts[0]
    step, spike = chart.series
    end = TOP + 2 * N_SWAPS - 1
    assert step.val.numRef.f == f"'OIS Graph'!$K${TOP}:$K${end}"
    assert spike.val.numRef.f == f"'OIS Graph'!$L${TOP}:$L${end}"
    assert step.cat.numRef.f == f"'OIS Graph'!$J${TOP}:$J${end}"
    assert chart.visible_cells_only is False
    assert 0 < chart.y_axis.scaling.min < 0.032


def test_only_a_steps_first_point_can_carry_a_marker(graph):
    """Edge: the marker formula is #N/A off special days and on every step's end."""
    assert graph[f"L{TOP}"].value == f'=IF(H{TOP}="",NA(),F{TOP})'
    assert graph[f"L{TOP + 1}"].value == "=NA()"
    assert f"'SOFR Inputs'!$B${DAYS_TOP}:$B$" in graph[f"H{TOP}"].value


def test_first_row_has_no_previous_delta():
    """Edge: the first swap has nothing before it to compare to."""
    ws = Workbook().active
    build_ois_graph(ws, SHAPE)
    assert ws[f"G{TOP}"].value is None
    assert ws[f"G{TOP + 1}"].value.startswith("=IF(AND(ISNUMBER(")


def test_missing_shape_keys_fail():
    """Failure: without the special-day range the sheet cannot be built."""
    with pytest.raises(KeyError, match="days_rows"):
        build_ois_graph(Workbook().active, {"days_top": 19})
