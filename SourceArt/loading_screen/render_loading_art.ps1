# Renders the page of build_loading_art.py with headless Edge (transparent background, profile on drive E) and cuts it up.
param([string]$Work = 'E:\unreal\.wp-claude\scratch\loading\art')
$edge = 'C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe'; $out = 'E:\unreal\WeirdPackage\SourceArt\loading_screen'
$ffmpeg = 'E:\unreal\.wp-claude\tools\ffmpeg\extract\ffmpeg-9.1-essentials_build\bin\ffmpeg.exe'
$list = @(Get-Content "$Work\list.txt"); $size = $list[0] -replace ' ', ','
$p = Start-Process $edge -PassThru -WindowStyle Hidden -ArgumentList "--headless=new --disable-gpu --no-first-run --user-data-dir=$Work\prof --allow-file-access-from-files --hide-scrollbars --default-background-color=00000000 --window-size=$size --screenshot=$Work\all.png file:///$($Work -replace '\\','/')/all.html"
if (-not $p.WaitForExit(60000)) { Stop-Process -Id $p.Id -Force; 'timeout' }
foreach ($line in $list[1..($list.Count - 1)]) { $n, $w, $h, $y = $line -split ' '; & $ffmpeg -y -loglevel error -i "$Work\all.png" -vf "crop=${w}:${h}:0:$y" "$out\$n.png" }
Get-ChildItem $out -Filter *.png | ForEach-Object { "$($_.Name) $($_.Length)" }
