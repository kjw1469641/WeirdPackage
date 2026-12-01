# Renders slides/*.html to slides/png/*.png with headless Edge (1920x1080; chief.html 512x512 with a transparent
# background). Profile on drive E. Run after make_tv_tutorial_art.py.
$edge = 'C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe'
$profile = 'E:\unreal\.wp-claude\scratch\edge-profile'
$dir = Join-Path $PSScriptRoot 'slides'
$out = Join-Path $dir 'png'
New-Item -ItemType Directory -Force $out | Out-Null
foreach ($html in Get-ChildItem $dir -Filter *.html) {
    $name = [IO.Path]::GetFileNameWithoutExtension($html.Name)
    $size = if ($name -eq 'chief') { '512,512' } else { '1920,1080' }
    $bg = if ($name -eq 'chief') { '--default-background-color=00000000' } else { '' }
    $url = 'file:///' + ($html.FullName -replace '\\', '/')
    $args = "--headless=new --disable-gpu --user-data-dir=$profile --allow-file-access-from-files --hide-scrollbars --window-size=$size --virtual-time-budget=3000 $bg --screenshot=$out\$name.png $url"
    $p = Start-Process -FilePath $edge -ArgumentList $args -PassThru -WindowStyle Hidden
    $p.WaitForExit(30000) | Out-Null
}
Get-ChildItem $out -Filter *.png | Select-Object Name, Length
