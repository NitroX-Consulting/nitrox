"""
Cell-writing helpers shared by the workbook builder and its sheet modules.

Kept apart from ``build_workbook.py`` so each sheet module can use them without
importing the builder (which imports the sheet modules).
"""

from __future__ import annotations

from openpyxl import Workbook
from openpyxl.styles import Alignment, Border, Font, PatternFill, Side
from openpyxl.workbook.defined_name import DefinedName
from openpyxl.worksheet.formula import ArrayFormula
from openpyxl.worksheet.worksheet import Worksheet

# Styling follows the 2012-2016 NitroX workbooks -- Calibri, blue labels, dark
# red results, ruled tables -- on a white page with very light grey headers.
_CAL = "Calibri"
TITLE = Font(name=_CAL, bold=True, size=16, color="0070C0")
SECTION = Font(name=_CAL, bold=True, size=12, color="0070C0")  # a block's title
HEAD = Font(name=_CAL, bold=True, color="1F4E79")              # a column header
LABEL = Font(name=_CAL, bold=True, color="262626")             # a row label
INPUT = Font(name=_CAL, color="0070C0")                        # blue = you may change it
OUTPUT = Font(name=_CAL, color="C00000")                       # dark red = computed
TOTAL = Font(name=_CAL, bold=True, color="C00000")             # a headline result
NOTE = Font(name=_CAL, italic=True, color="7F7F7F")            # explanatory text
BOLD = Font(name=_CAL, bold=True)
NORMAL = Font(name=_CAL)
_HANDLE_FONT = Font(name=_CAL, italic=True, size=9, color="7F7F7F")

_GREY = PatternFill("solid", fgColor="F2F2F2")   # headers, totals, handles
_LIGHT = PatternFill("solid", fgColor="FAFAFA")  # row labels
_INPUT_FILL = PatternFill("solid", fgColor="FFFFCC")  # light yellow: inputs, as in 2016
_RULE = Side(style="thin", color="D9D9D9")
_GRID = Border(left=_RULE, right=_RULE, top=_RULE, bottom=_RULE)
_HEAD_BORDER = Border(left=_RULE, right=_RULE, top=_RULE,
                      bottom=Side(style="thin", color="8EA9C1"))
_CENTER = Alignment(horizontal="center", vertical="center")
_LEFT = Alignment(horizontal="left", vertical="center")

DATE_FMT = "yyyy-mm-dd"
PCT_FMT = "0.0000%"


def style_cell(cell, font: Font | None, handle: bool = False) -> None:
    """
    Apply the workbook's look to one cell from its role.

    The role is the font constant the caller passed (HEAD, LABEL, INPUT, ...);
    a formula with no role is a computed result. Text with no role is a note.

    Args:
        cell: The openpyxl cell, value already set.
        font (Font | None): The role constant, or None.
        handle (bool): The cell holds an object handle.
    """
    value = cell.value
    is_formula = (isinstance(value, str) and value.startswith("=")) or         isinstance(value, ArrayFormula)
    if handle:
        cell.font, cell.fill, cell.border, cell.alignment = _HANDLE_FONT, _GREY, _GRID, _LEFT
    elif font is HEAD:
        cell.font, cell.fill, cell.border, cell.alignment = HEAD, _GREY, _HEAD_BORDER, _CENTER
    elif font is LABEL:
        cell.font, cell.fill, cell.border, cell.alignment = LABEL, _LIGHT, _GRID, _LEFT
    elif font is INPUT:
        cell.font, cell.fill, cell.border, cell.alignment = INPUT, _INPUT_FILL, _GRID, _CENTER
    elif font is TOTAL:
        cell.font, cell.fill, cell.border, cell.alignment = TOTAL, _GREY, _GRID, _CENTER
    elif font is not None:
        cell.font = font  # TITLE, SECTION, NOTE, BOLD, NORMAL: free text, no rule
    elif is_formula:
        cell.font, cell.border, cell.alignment = OUTPUT, _GRID, _CENTER
    elif isinstance(value, (int, float)):
        cell.font, cell.border, cell.alignment = NORMAL, _GRID, _CENTER
    elif value is not None:
        cell.font = NOTE


def style_result(cell) -> None:
    """
    Style a computed cell that holds no formula of its own (an array's tail).

    Args:
        cell: The openpyxl cell.
    """
    cell.font, cell.border, cell.alignment = OUTPUT, _GRID, _CENTER


def finish_sheet(ws: Worksheet, freeze: str = "A3") -> None:
    """
    Sheet-level look: no gridlines (a white page), 90% zoom, frozen titles.

    Args:
        ws (Worksheet): The sheet.
        freeze (str): Top-left cell of the scrolling area.
    """
    ws.sheet_view.showGridLines = False
    ws.sheet_view.zoomScale = 90
    ws.freeze_panes = freeze


def nx(name: str, *args: object) -> str:
    """
    Write a NitroX call as Excel stores it.

    Excel saves add-in functions with an ``_xll.`` prefix; writing them that way
    is what makes the file resolve the moment the add-in is loaded. ``None``
    arguments become empty slots, which the add-in reads as "omitted".

    Args:
        name (str): Function name without the prefix, e.g. ``nxSwap.VanillaInit``.
        *args (object): Argument texts (cell refs or literals), or None.

    Returns:
        str: The formula body, without the leading ``=``.
    """
    # Reason: trailing omitted arguments are dropped rather than written as
    # ",,," so the formula reads like one a person would type.
    items = list(args)
    while items and items[-1] is None:
        items.pop()
    return f"_xll.{name}(" + ",".join("" if a is None else str(a) for a in items) + ")"


def q(text: str) -> str:
    """
    Quote a string literal for a formula.

    Args:
        text (str): The literal.

    Returns:
        str: The literal in double quotes.
    """
    return '"' + text.replace('"', '""') + '"'


def put(ws: Worksheet, ref: str, value: object, font: Font | None = None,
        fmt: str | None = None, handle: bool = False) -> None:
    """
    Write one cell with optional styling.

    Args:
        ws (Worksheet): Target sheet.
        ref (str): Cell reference.
        value (object): Value, or a formula body (written with a leading ``=``
            when it is a string that starts with ``_xll.`` or ``=``).
        font (Font | None): The cell's role (HEAD, LABEL, INPUT, ...); see style_cell.
        fmt (str | None): Number format.
        handle (bool): Shade the cell as an object handle.
    """
    if isinstance(value, str) and value.startswith("_xll."):
        value = "=" + value
    cell = ws[ref]
    cell.value = value
    style_cell(cell, font, handle)
    if fmt:
        cell.number_format = fmt


def name(wb: Workbook, label: str, ref: str) -> None:
    """
    Add a workbook-level defined name.

    Args:
        wb (Workbook): Workbook.
        label (str): Name.
        ref (str): Absolute reference, e.g. ``Market!$C$3``.
    """
    wb.defined_names[label] = DefinedName(label, attr_text=ref)
