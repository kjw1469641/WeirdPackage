$exe = 'E:\epic games\UE_5.7\Engine\Binaries\Win64\UnrealEditor.exe'
$proj = 'E:\unreal\WeirdPackage\WeirdPackage.uproject'
$logs = 'E:\unreal\WeirdPackage\Saved\Logs'
$common = '-game -nullrhi -nosound -unattended -nosplash -nop4 -WPAutoTest -log -ExecCmds="t.MaxFPS 60"'
Remove-Item "$logs\AutoTest_Server.log","$logs\AutoTest_Client.log" -ErrorAction SilentlyContinue
$srv = Start-Process -FilePath $exe -ArgumentList "`"$proj`" /Game/Maps/DeliveryTestMap?listen -port=7787 $common -abslog=`"$logs\AutoTest_Server.log`"" -PassThru -WindowStyle Hidden
Start-Sleep -Seconds 25
$cli = Start-Process -FilePath $exe -ArgumentList "`"$proj`" 127.0.0.1:7787 $common -abslog=`"$logs\AutoTest_Client.log`"" -PassThru -WindowStyle Hidden
$deadline = (Get-Date).AddSeconds(480)
while ((Get-Date) -lt $deadline -and (-not $srv.HasExited -or -not $cli.HasExited)) { Start-Sleep -Seconds 3 }
if (-not $srv.HasExited) { Stop-Process -Id $srv.Id -Force; 'server killed' }
if (-not $cli.HasExited) { Stop-Process -Id $cli.Id -Force; 'client killed' }
'finished'
