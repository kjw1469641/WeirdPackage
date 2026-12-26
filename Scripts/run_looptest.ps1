# Several rounds in a row, two players (-WPFullLoop). Starts at round 1 whatever the debug start round is.
param([string]$Extra="", [int]$Round=1)
$exe='E:\epic games\UE_5.7\Engine\Binaries\Win64\UnrealEditor.exe'; $logs='E:\unreal\WeirdPackage\Saved\Logs'
$common="-game -nullrhi -nosound -unattended -nosplash -nop4 -WPAutoTest -WPFullLoop -WPStartRound=$Round -log -ExecCmds=`"t.MaxFPS 60`" $Extra"; $S="$logs\LoopTest_Server.log"; $C="$logs\LoopTest_Client.log"
Remove-Item $S,$C -ErrorAction SilentlyContinue
$srv=Start-Process $exe -ArgumentList "`"E:\unreal\WeirdPackage\WeirdPackage.uproject`" /Game/Maps/DeliveryTestMap?listen -port=7787 $common -abslog=`"$S`"" -PassThru -WindowStyle Hidden; $srv.PriorityClass='BelowNormal'
$t=(Get-Date).AddSeconds(200); while ((Get-Date) -lt $t -and -not ((Test-Path $S) -and (Select-String -Path $S -Pattern 'Bringing World .*DeliveryTestMap.* up for play' -Quiet))) { Start-Sleep 1 }
$cli=Start-Process $exe -ArgumentList "`"E:\unreal\WeirdPackage\WeirdPackage.uproject`" 127.0.0.1:7787 $common -abslog=`"$C`"" -PassThru -WindowStyle Hidden; $cli.PriorityClass='BelowNormal'
$t=(Get-Date).AddSeconds(540); while ((Get-Date) -lt $t -and -not $srv.HasExited) { Start-Sleep 2 }
foreach ($p in $srv,$cli) { if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force } }
foreach ($f in $S,$C) { "--- $f"; Select-String -Path $f -Pattern '\] (st=\S+ )?(PASS|FAIL|SYNC|DONE|TIMEOUT|BEGIN)|\[WPAutoTest\].*(PASS|FAIL|SYNC|DONE|TIMEOUT|STATE)|Fatal error|Ensure condition|LogScript: Warning|Accessed None' | ForEach-Object { ($_.Line -replace '^.*?\[WPAutoTest\]','') } | ForEach-Object { $_.Substring(0,[Math]::Min(230,$_.Length)) } }
