<#
.SYNOPSIS
    Give the four Serial Hub CDC interfaces channel-specific names in Windows.

.DESCRIPTION
    The in-box usbser.sys driver always labels CDC-ACM ports
    "USB Serial Device (COMx)".  Windows takes the device title from the
    driver INF, not from the USB iInterface string, so the firmware cannot
    change the Device Manager title by itself.

    This script writes a per-device FriendlyName value under
    HKLM\SYSTEM\CurrentControlSet\Enum\USB\VID_2E8A&PID_000B&MI_0x\<instance>.
    No driver is installed and the change persists for that board serial.

    Run tools\rename_serial_hub_ports.cmd (double-click) for automatic
    elevation, or run this script from an elevated PowerShell.

.PARAMETER Restore
    Remove the custom FriendlyName values and fall back to the driver title.

.PARAMETER Restart
    Restart each device with pnputil after renaming so Device Manager
    refreshes immediately.  Without this switch, unplug and replug the board.

.PARAMETER DryRun
    Show what would be changed without writing the registry.  Can be used
    without Administrator rights.

.EXAMPLE
    .\rename_serial_hub_ports.ps1

.EXAMPLE
    .\rename_serial_hub_ports.ps1 -Restart

.EXAMPLE
    .\rename_serial_hub_ports.ps1 -DryRun

.EXAMPLE
    .\rename_serial_hub_ports.ps1 -Restore
#>
[CmdletBinding()]
param(
    [switch]$Restore,
    [switch]$Restart,
    [switch]$DryRun
)

$ErrorActionPreference = 'Stop'

$Vid = '2E8A'
$ProductId = '000B'

$channelNames = @{
    0 = 'Serial Hub Ch0 - UART0'
    1 = 'Serial Hub Ch1 - UART1'
    2 = 'Serial Hub Ch2 - PIO UART0'
    3 = 'Serial Hub Ch3 - PIO UART1'
}

$isAdmin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole(
    [Security.Principal.WindowsBuiltInRole]::Administrator)

if (-not $isAdmin -and -not $DryRun) {
    Write-Error 'This script must run as Administrator. Use tools\rename_serial_hub_ports.cmd, or open an elevated PowerShell.'
    exit 1
}

function Get-HubDevices {
    # Map PnP instance ID -> COM name (e.g. COM5).
    $ports = @{}
    foreach ($p in Get-CimInstance Win32_SerialPort -ErrorAction SilentlyContinue) {
        if ($p.PNPDeviceID -and $p.DeviceID) {
            $ports[$p.PNPDeviceID] = $p.DeviceID
        }
    }

    # Four CDC functions occupy interfaces 0/1, 2/3, 4/5 and 6/7.
    # The composite child hardware ID uses the first interface number,
    # so the functions are MI_00, MI_02, MI_04 and MI_06.
    $miToChannel = @{ 0 = 0; 2 = 1; 4 = 2; 6 = 3 }
    $pattern = '^USB\\VID_' + $Vid + '&PID_' + $ProductId + '&MI_0([0246])\\'

    foreach ($dev in Get-CimInstance Win32_PnPEntity -ErrorAction Stop) {
        if ($dev.PNPDeviceID -and ($dev.PNPDeviceID -match $pattern)) {
            $channel = $miToChannel[[int]$Matches[1]]
            [pscustomobject]@{
                Channel    = $channel
                InstanceId = $dev.PNPDeviceID
                Port       = $ports[$dev.PNPDeviceID]
            }
        }
    }
}

$devices = @(Get-HubDevices | Sort-Object Channel)

if ($devices.Count -eq 0) {
    Write-Host "No Serial Hub interfaces found (USB\VID_$Vid&PID_$ProductId&MI_00/02/04/06)." -ForegroundColor Yellow
    Write-Host 'Plug in the board, wait for enumeration, then run this script again.'
    exit 1
}

foreach ($dev in $devices) {
    $regPath = Join-Path 'HKLM:\SYSTEM\CurrentControlSet\Enum' $dev.InstanceId

    if (-not (Test-Path -LiteralPath $regPath)) {
        Write-Warning "Registry key not found: $regPath"
        continue
    }

    if ($Restore) {
        if ($DryRun) {
            Write-Host ("Ch{0}: would remove FriendlyName ({1})" -f $dev.Channel, $dev.Port)
        } else {
            Remove-ItemProperty -LiteralPath $regPath -Name FriendlyName -ErrorAction SilentlyContinue
            Write-Host ("Ch{0}: removed FriendlyName ({1})" -f $dev.Channel, $dev.Port)
        }
    } else {
        $name = $channelNames[$dev.Channel]
        if ($dev.Port) {
            $name += " ($($dev.Port))"
        }

        if ($DryRun) {
            Write-Host ("Ch{0} -> {1}" -f $dev.Channel, $name) -ForegroundColor Green
        } else {
            try {
                New-ItemProperty -LiteralPath $regPath -Name FriendlyName `
                    -Value $name -PropertyType String -Force | Out-Null
                Write-Host ("Ch{0} -> {1}" -f $dev.Channel, $name) -ForegroundColor Green
            } catch {
                Write-Warning ("Ch{0}: cannot write FriendlyName: {1}" -f $dev.Channel, $_.Exception.Message)
                Write-Host '  Run from an elevated PowerShell, or take ownership of:'
                Write-Host "  $regPath"
                continue
            }
        }
    }

    if ($Restart -and -not $DryRun) {
        $out = & pnputil.exe /restart-device "$($dev.InstanceId)" 2>&1
        if ($LASTEXITCODE -ne 0) {
            Write-Warning ("Ch{0}: restart failed: {1}" -f $dev.Channel, ($out -join ' '))
            Write-Host '  Close any program using the port, or unplug and replug the board.'
        }
    }
}

if (-not $Restart -and -not $DryRun) {
    Write-Host ''
    Write-Host 'Names stored. Unplug and replug the board (or rerun with -Restart)' -ForegroundColor Cyan
    Write-Host 'to refresh Device Manager / the COM port list.'
}

exit 0
