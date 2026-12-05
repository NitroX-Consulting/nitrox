"""Tests for the demo's FOMC step dates: published, and extrapolated for 2028."""

from __future__ import annotations

import datetime as dt
import sys
from pathlib import Path

import pytest
from openpyxl import load_workbook

DEMO = Path(__file__).resolve().parents[3] / "examples" / "excel" / "rfr_demo"
sys.path.insert(0, str(DEMO))

from build_workbook import build  # noqa: E402
from market_data import (  # noqa: E402
    FOMC_EFFECTIVE,
    fomc_2028_extrapolated,
    us_election_day,
    wednesday,
)
from sheet_sofr_inputs import FOMC_TOP  # noqa: E402


def test_2028_follows_the_fed_pattern():
    """Each 2028 step is the day after a Wednesday decision, Nov after Election Day."""
    got = [d for d, _, _ in fomc_2028_extrapolated()]
    assert got == [dt.date(2028, 3, 16), dt.date(2028, 4, 27), dt.date(2028, 6, 15),
                   dt.date(2028, 7, 27), dt.date(2028, 9, 21), dt.date(2028, 11, 10),
                   dt.date(2028, 12, 14)]
    assert all(src.startswith("Extrapolated: ") for _, _, src in fomc_2028_extrapolated())


def test_published_dates_are_the_feds():
    """2027's revised schedule: no December meeting, no step for the October strategy one."""
    published = {d for d, _, src in FOMC_EFFECTIVE if not src.startswith("Extrapolated")}
    assert dt.date(2027, 11, 18) in published and dt.date(2027, 6, 10) in published
    assert not any(d.year == 2027 and d.month in (10, 12) for d in published)
    assert dt.date(2028, 1, 27) in published


def test_last_wednesday_on_the_last_day():
    """Edge: May 31, 2028 is itself a Wednesday; Election Days are the right Tuesdays."""
    assert wednesday(2028, 5, -1) == dt.date(2028, 5, 31)
    assert wednesday(2028, 3, 1) == dt.date(2028, 3, 1)
    assert [us_election_day(y) for y in (2020, 2024, 2028)] == [
        dt.date(2020, 11, 3), dt.date(2024, 11, 5), dt.date(2028, 11, 7)]


def test_bad_wednesday_rank_fails():
    """Failure: there is no 5th-Wednesday rule."""
    with pytest.raises(ValueError):
        wednesday(2028, 3, 5)


def test_sheet_states_each_source(tmp_path):
    """SOFR Inputs shows, beside each date, whether it is published or extrapolated."""
    path = tmp_path / "demo.xlsx"
    build(path)
    ws = load_workbook(path)["SOFR Inputs"]
    assert ws[f"O{FOMC_TOP - 1}"].value == "Source"
    for i, (day, _, src) in enumerate(FOMC_EFFECTIVE):
        assert ws[f"M{FOMC_TOP + i}"].value.date() == day
        assert ws[f"O{FOMC_TOP + i}"].value == src
