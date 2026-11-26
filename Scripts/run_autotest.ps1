param([string]$CarrySize = 'L', [switch]$RenderClient, [switch]$RenderServer, [string]$Extra = '', [string]$Cmds = '')
$exe = 'E:\epic games\UE_5.7\Engine\Binaries\Win64\UnrealEditor.exe'
$proj = 'E:\unreal\WeirdPackage\WeirdPackage.uproject'
$logs = 'E:\unreal\WeirdPackage\Saved\Logs'
$common = '-game -nullrhi -nosound -unattended -nosplash -nop4 -WPAutoTest -WPCarrySize=' + $CarrySize + ' -log -ExecCmds="t.MaxFPS 60' + $(if ($Cmds) { ", $Cmds" } else { "" }) + '" ' + $Extra
# -Extra '-WPNoCarryBodyStop': walking into a wall pushes the held box into the body again (before/after shots).
Remove-Item "$logs\AutoTest_Server.log","$logs\AutoTest_Client.log" -ErrorAction SilentlyContinue
# -RenderServer: the host renders too, for third-person shots of the client carrying (tp_carry_*).
$srvCommon = $common
if ($RenderServer) { $srvCommon = $common.Replace('-nullrhi', '-RenderOffscreen -windowed -ResX=1280 -ResY=720') }
$srv = Start-Process -FilePath $exe -ArgumentList "`"$proj`" /Game/Maps/DeliveryTestMap?listen -port=7787 $srvCommon -abslog=`"$logs\AutoTest_Server.log`"" -PassThru -WindowStyle Hidden
Start-Sleep -Seconds 25
# -RenderClient: the client renders offscreen (no -nullrhi) so the test can take first-person screenshots.
$cliCommon = $common
if ($RenderClient) { $cliCommon = $common.Replace('-nullrhi', '-RenderOffscreen -windowed -ResX=1280 -ResY=720') }
$cli = Start-Process -FilePath $exe -ArgumentList "`"$proj`" 127.0.0.1:7787 $cliCommon -abslog=`"$logs\AutoTest_Client.log`"" -PassThru -WindowStyle Hidden
$deadline = (Get-Date).AddSeconds(480)
while ((Get-Date) -lt $deadline -and (-not $srv.HasExited -or -not $cli.HasExited)) { Start-Sleep -Seconds 3 }
if (-not $srv.HasExited) { Stop-Process -Id $srv.Id -Force; 'server killed' }
if (-not $cli.HasExited) { Stop-Process -Id $cli.Id -Force; 'client killed' }
'finished'
