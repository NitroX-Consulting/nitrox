# check-xll-loads.ps1 -- prove NitroX.xll loads into a real Excel and answers.
#
# The only check in the repo that exercises the add-in rather than the library.
# Everything in tests/ runs against the portable backend (nx_host_portable.cpp),
# which has no Excel in it by design; this is the other side of that line.
#
#   pwsh -File scripts/check-xll-loads.ps1 [-Xll <path>] [-Generated generated|generated_step1]
#
# -Generated names the generated layer the .xll was built from (the full add-in,
# or the step-1 profile built with -DNITROX_PROFILE=step1). It defaults to
# `generated` when the source tree has it, else `generated_step1`. The expected
# function count and the first and last names are read from its registration
# table.
#
# Exit code 0 if every assertion holds, 1 otherwise. Windows + Excel only.
#
# Two things it is careful about, both learned the hard way:
#
#  * It runs Excel through a job with a timeout. A registration failure inside
#    xlAutoOpen can raise a MODAL dialog that Application.DisplayAlerts = false
#    does not suppress, and without a watchdog an unattended
#    run simply hangs forever on a box nobody is there to click.
#  * It kills the Excel process in a finally block. A COM-automated Excel that
#    is never told to quit stays resident, invisible, holding the .xll open, and
#    the next build then fails to link with a sharing violation.

[CmdletBinding()]
param(
    [string] $Xll,
    [ValidateSet('', 'generated', 'generated_step1')]
    [string] $Generated = '',
    [int]    $TimeoutSeconds = 120
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

# Reason: resolved here rather than as a param() default. Windows PowerShell 5.1
# leaves $PSScriptRoot empty while binding parameter defaults, so the default
# built there is a bare '..\build\NitroX.xll' relative to wherever the caller
# happened to be -- which fails with an unhelpful Join-Path error.
if (-not $Xll) {
    $Xll = Join-Path $PSScriptRoot '..\build\NitroX.xll'
}
$Xll = [System.IO.Path]::GetFullPath($Xll)
if (-not (Test-Path $Xll)) {
    Write-Error "not built: $Xll`nConfigure with -DNITROX_BUILD_XLL=ON -DNITROX_XLCALL_DIR=<sdk> and build the nitrox_xll target."
    exit 1
}

if (-not $Generated) {
    $Generated = if (Test-Path (Join-Path $PSScriptRoot '..\NitroxXll\NitroX\generated')) {
        'generated' } else { 'generated_step1' }
}

# The registration table xllgen emitted: what this .xll must register, in order.
$regTable = Join-Path $PSScriptRoot "..\NitroxXll\NitroX\$Generated\nx_registrations.gen.cpp"
$regNames = @(Select-String -Path $regTable -Pattern '/\* name\s+\*/ "([^"]+)"' |
              ForEach-Object { $_.Matches[0].Groups[1].Value })
if ($regNames.Count -eq 0) {
    Write-Error "no registrations found in $regTable"
    exit 1
}
$regCount = $regNames.Count

$work = {
    param($xllPath, $regCount)

    $excel = $null
    try {
        $excel = New-Object -ComObject Excel.Application
        $excel.Visible = $false
        $excel.DisplayAlerts = $false

        if (-not $excel.RegisterXLL($xllPath)) {
            throw "RegisterXLL returned false -- Excel refused $xllPath"
        }

        $wb = $excel.Workbooks.Add()
        $ws = $wb.Worksheets.Item(1)

        # Reason: written into cells rather than handed to Evaluate(). They are
        # different routes into an xll, and the cell one is what a user's
        # workbook does and therefore the one that has to work.
        $probes = [ordered]@{
            'A1' = '=NITROX.PING()'
            'A2' = '=NITROX.REGCOUNT()'
            'A3' = '=NITROX.REGNAME(0)'
            'A4' = "=NITROX.REGNAME($($regCount - 1))"
            'A5' = "=NITROX.REGNAME($regCount)"
            'A6' = '=NITROX.REGNAME(-1)'
        }
        foreach ($cell in $probes.Keys) { $ws.Range($cell).Formula = $probes[$cell] }

        # --- a real function, end to end ---------------------------------
        #
        # The same 2x2 grid on axes {1,2} x {10,20} that tests/test_xll_matrix.cpp
        # builds against the portable backend. One export creates a handle, a
        # second consumes it, and the corners must come back exactly because they
        # are grid points. This is the first NitroX calculation ever done in a
        # cell on this toolchain.
        $ws.Range('E1').Value2 = 1;  $ws.Range('E2').Value2 = 2      # RowAxis
        $ws.Range('F1').Value2 = 10; $ws.Range('G1').Value2 = 20     # ColAxis
        $ws.Range('F2').Value2 = 100; $ws.Range('G2').Value2 = 200   # M
        $ws.Range('F3').Value2 = 300; $ws.Range('G3').Value2 = 400

        $ws.Range('C1').Formula = '=nxMatrix.Init("myMatrix",E1:E2,"l","l","l",F1:G1,"l","l","l",F2:G3)'
        $ws.Range('C2').Formula = '=INDEX(nxMatrix.GetVal(C1,E1:E2,F1:G1,TRUE),1,1)'
        $ws.Range('C3').Formula = '=INDEX(nxMatrix.GetVal(C1,E1:E2,F1:G1,TRUE),2,2)'
        # An error must arrive as the library's own message, not as #VALUE!.
        $ws.Range('C4').Formula = '=nxMatrix.GetVal("nonsense",E1:E2,F1:G1,TRUE)'
        # Mixed-type rectangle: the one function returning nx::Value's Grid.
        $ws.Range('C5').Formula = '=INDEX(NitroX_VersionInfo(),1,1)'

        # Handles must not pile up. C6 makes a matrix and consumes it inside one
        # formula -- the shape the calculation-ended sweep exists for; C1 is
        # replaced on every recalculation. Before 2026-12-05 every full
        # recalculation added two objects here and nothing removed them.
        $ws.Range('C6').Formula = '=INDEX(nxMatrix.GetVal(nxMatrix.Init("m",E1:E2,"l","l","l",F1:G1,"l","l","l",F2:G3),E1:E2,F1:G1,TRUE),2,2)'

        $excel.Calculate()
        $handlesBefore = $excel.Evaluate('NITROX.HANDLECOUNT()')
        for ($i = 0; $i -lt 3; $i++) { $excel.CalculateFull() }
        $handlesAfter = $excel.Evaluate('NITROX.HANDLECOUNT()')

        $out = [ordered]@{}
        foreach ($cell in $probes.Keys) { $out[$cell] = $ws.Range($cell).Text }
        foreach ($cell in 'C1','C2','C3','C4','C5','C6') { $out[$cell] = $ws.Range($cell).Text }
        $out['handles'] = "$handlesBefore -> $handlesAfter"

        $wb.Close($false)
        return $out
    }
    finally {
        if ($excel) {
            try { $excel.Quit() } catch { }
            try { [void][System.Runtime.InteropServices.Marshal]::ReleaseComObject($excel) } catch { }
        }
    }
}

Write-Host "xll : $Xll"

$job = Start-Job -ScriptBlock $work -ArgumentList $Xll, $regCount
try {
    if (-not (Wait-Job $job -Timeout $TimeoutSeconds)) {
        Write-Host ''
        Write-Host "FAIL: timed out after ${TimeoutSeconds}s." -ForegroundColor Red
        Write-Host 'Something inside xlAutoOpen is almost certainly showing a modal dialog.'
        Stop-Job $job
        exit 1
    }
    $results = Receive-Job $job
}
finally {
    Remove-Job $job -Force -ErrorAction SilentlyContinue
    # Reason: unconditional. If the job died mid-way, its Excel never got Quit.
    Get-Process EXCEL -ErrorAction SilentlyContinue |
        Where-Object { $_.MainWindowTitle -eq '' } |
        Stop-Process -Force -ErrorAction SilentlyContinue
}

# --- assertions ------------------------------------------------------------
#
# Expectations, not just a dump. REGCOUNT and the first and last names come from
# the registration table `xllgen emit` wrote, which `xllgen validate` reproduces
# from the model; an .xll built from a stale or different table fails here.

$expected = [ordered]@{
    'A2' = "$regCount"
    'A3' = $regNames[0]
    'A4' = $regNames[-1]
    'A5' = '#N/A'              # index == count, out of range
    'A6' = '#N/A'              # negative index
    'C2' = '100'               # grid corner (1, 10), exactly
    'C3' = '400'               # grid corner (2, 20), exactly
    'C6' = '400'               # made and consumed inside one formula
    'handles' = '1 -> 1'       # only C1's object is live, before and after
}

$failed = 0
Write-Host ''
Write-Host '--- results ---'
Write-Host ("{0,-4} {1,-22} {2}" -f 'cell', 'got', 'verdict')

# PING carries a build timestamp, so it is checked for shape rather than value.
$ping = [string]$results['A1']
if ($ping -like 'NitroX xll backend alive*') {
    Write-Host ("{0,-4} {1,-22} ok" -f 'A1', 'NitroX xll backend...')
} else {
    Write-Host ("{0,-4} {1,-22} FAIL (expected a 'NitroX xll backend alive' banner)" -f 'A1', $ping) -ForegroundColor Red
    $failed++
}

# A rejected handle must surface the library's own message, which names what it
# expected. #VALUE! here would mean the error path throws the message away.
$err = [string]$results['C4']
if ($err -like '*NxMatrixPtr*') {
    Write-Host ("{0,-4} {1,-22} ok" -f 'C4', 'Error : ...NxMatrixPtr')
} else {
    Write-Host ("{0,-4} {1,-22} FAIL (expected a message naming NxMatrixPtr)" -f 'C4', $err) -ForegroundColor Red
    $failed++
}

# A handle, registered by the backend. Checked for shape: each recalculation
# makes a new one, so the number depends on how often Excel evaluated C1.
$h = [string]$results['C1']
if ($h -match '^NxMatrixPtr:\d+$') {
    Write-Host ("{0,-4} {1,-22} ok" -f 'C1', $h)
} else {
    Write-Host ("{0,-4} {1,-22} FAIL (expected an NxMatrixPtr handle)" -f 'C1', $h) -ForegroundColor Red
    $failed++
}

# host_info() reads the add-in's own version resource through the backend.
$ver = [string]$results['C5']
if ($ver -and $ver -ne '#VALUE!' -and $ver -notlike '#*') {
    Write-Host ("{0,-4} {1,-22} ok" -f 'C5', $ver)
} else {
    Write-Host ("{0,-4} {1,-22} FAIL (NitroX_VersionInfo returned an error)" -f 'C5', $ver) -ForegroundColor Red
    $failed++
}

foreach ($cell in $expected.Keys) {
    $got = [string]$results[$cell]
    if ($got -eq $expected[$cell]) {
        Write-Host ("{0,-4} {1,-22} ok" -f $cell, $got)
    } else {
        Write-Host ("{0,-4} {1,-22} FAIL (expected '{2}')" -f $cell, $got, $expected[$cell]) -ForegroundColor Red
        $failed++
    }
}

# The add-in's own load-time diagnostics. A registration that Excel refused is
# recorded here with its return code rather than raised as a dialog.
$log = Join-Path $env:TEMP 'nitrox_xll.log'
if (Test-Path $log) {
    Write-Host ''
    Write-Host "--- $log ---"
    Get-Content $log | Select-Object -Last 20 | ForEach-Object { Write-Host $_ }
    if (Select-String -Path $log -Pattern 'FAILED' -Quiet) {
        Write-Host 'FAIL: the log records a rejected registration.' -ForegroundColor Red
        $failed++
    }
}

Write-Host ''
if ($failed -eq 0) {
    Write-Host 'PASS: the add-in loads, registers and evaluates.' -ForegroundColor Green
    exit 0
}
Write-Host "FAIL: $failed check(s) failed." -ForegroundColor Red
exit 1
