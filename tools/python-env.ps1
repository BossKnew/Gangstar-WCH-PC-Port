if (-not $Python) {
    if (Test-Path -LiteralPath '.venv\Scripts\python.exe') { $Python='.venv\Scripts\python.exe' }
    elseif (Get-Command py -ErrorAction SilentlyContinue) { $Python='py' }
    else { $Python='python' }
}
