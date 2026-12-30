<#
Sends the PC's time and the local weather to the Corne dongle's screen over USB.
Works in the Windows PowerShell 5.1 that comes with Windows; nothing to install.

  .\dongle_sync.ps1 -Install      start now and at every sign-in, weather for where this PC is
  .\dongle_sync.ps1 -Once         send once and show what was sent
  .\dongle_sync.ps1 -Uninstall    stop, and don't start at sign-in any more

With -Install, add -City "Name" for a fixed place instead, or -Fahrenheit for Fahrenheit.
The location comes from Windows (Settings > Privacy & security > Location). The weather comes
from open-meteo.com (free, no account), which receives the position rounded to about 10 km.
The message format is described in src/dongle_screen/pc_data.c.
#>
[CmdletBinding(DefaultParameterSetName = 'Run')]
param(
    [Parameter(ParameterSetName = 'Install', Mandatory)][switch]$Install,
    [Parameter(ParameterSetName = 'Install')][string]$City,
    [Parameter(ParameterSetName = 'Install')][switch]$Fahrenheit,
    [Parameter(ParameterSetName = 'Uninstall', Mandatory)][switch]$Uninstall,
    [Parameter(ParameterSetName = 'Once', Mandatory)][switch]$Once
)
$ErrorActionPreference = 'Stop'
[Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor 'Tls12'

$SendEverySeconds = 15      # also how soon a replugged dongle gets the time back
$WeatherEveryMinutes = 30
$WeatherRetryMinutes = 5
$SettingsFile = Join-Path $env:APPDATA 'corne-dongle-sync.json'
$Shortcut = Join-Path ([Environment]::GetFolderPath('Startup')) 'Corne dongle sync.lnk'
$MutexName = 'Local\CorneDongleSync'
$StopEventName = 'Local\CorneDongleSyncStop'

Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using Microsoft.Win32.SafeHandles;

public static class DongleHid {
    const ushort UsagePage = 0xFF43, Usage = 1;

    [StructLayout(LayoutKind.Sequential)]
    struct Caps {
        public ushort Usage, UsagePage, InputLength, OutputLength, FeatureLength;
        [MarshalAs(UnmanagedType.ByValArray, SizeConst = 27)] public ushort[] Rest;
    }

    [DllImport("hid.dll")] static extern void HidD_GetHidGuid(out Guid guid);
    [DllImport("hid.dll")] static extern bool HidD_GetPreparsedData(SafeFileHandle h, out IntPtr data);
    [DllImport("hid.dll")] static extern bool HidD_FreePreparsedData(IntPtr data);
    [DllImport("hid.dll")] static extern int HidP_GetCaps(IntPtr data, out Caps caps);
    [DllImport("hid.dll", SetLastError = true)]
    static extern bool HidD_SetOutputReport(SafeFileHandle h, byte[] report, int length);
    [DllImport("cfgmgr32.dll", CharSet = CharSet.Unicode)]
    static extern int CM_Get_Device_Interface_List_SizeW(out int length, ref Guid guid, string id, int flags);
    [DllImport("cfgmgr32.dll", CharSet = CharSet.Unicode)]
    static extern int CM_Get_Device_Interface_ListW(ref Guid guid, string id, char[] buffer, int length, int flags);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern SafeFileHandle CreateFileW(string path, uint access, uint share, IntPtr security,
                                             uint creation, uint flags, IntPtr template);

    static string[] Paths() {
        Guid guid; int length;
        HidD_GetHidGuid(out guid);
        if (CM_Get_Device_Interface_List_SizeW(out length, ref guid, null, 0) != 0) return new string[0];
        char[] buffer = new char[length];
        if (CM_Get_Device_Interface_ListW(ref guid, null, buffer, length, 0) != 0) return new string[0];
        return new string(buffer).Split(new[] { '\0' }, StringSplitOptions.RemoveEmptyEntries);
    }

    static bool IsDongle(SafeFileHandle handle) {
        IntPtr data; Caps caps;
        if (!HidD_GetPreparsedData(handle, out data)) return false;
        HidP_GetCaps(data, out caps);
        HidD_FreePreparsedData(data);
        return caps.UsagePage == UsagePage && caps.Usage == Usage;
    }

    /* False when no dongle with this firmware is connected. */
    public static bool Send(byte[] payload) {
        byte[] report = new byte[payload.Length + 1]; /* byte 0: report number, always 0 */
        payload.CopyTo(report, 1);
        bool sent = false;
        foreach (string path in Paths()) {
            if (path.IndexOf("vid_1d50&pid_615e", StringComparison.OrdinalIgnoreCase) < 0) continue;
            using (SafeFileHandle handle = CreateFileW(path, 0xC0000000, 3, IntPtr.Zero, 3, 0, IntPtr.Zero)) {
                if (!handle.IsInvalid && IsDongle(handle))
                    sent |= HidD_SetOutputReport(handle, report, report.Length);
            }
        }
        return sent;
    }
}
'@

# Numbers of enum dongle_weather in dongle_screen.h, from the WMO codes Open-Meteo uses.
function Get-WeatherIcon([int]$Code, [bool]$IsDay) {
    if ($Code -le 1) { if ($IsDay) { return 0 } else { return 1 } }
    if ($Code -eq 2) { return 2 }
    if ($Code -eq 3) { return 3 }
    if ($Code -in 45, 48) { return 4 }
    if ($Code -in 71, 73, 75, 77, 85, 86) { return 6 }
    if ($Code -ge 95) { return 7 }
    return 5
}

function ConvertTo-Invariant([double]$Number) {
    $Number.ToString('0.0', [Globalization.CultureInfo]::InvariantCulture)
}

# Where this PC is now, from Windows. Asked again for every weather update, so it follows a laptop.
function Get-CurrentPlace {
    Add-Type -AssemblyName System.Device
    $watcher = New-Object System.Device.Location.GeoCoordinateWatcher
    try {
        [void]$watcher.TryStart($true, [TimeSpan]::FromSeconds(10))
        for ($i = 0; $i -lt 60 -and $watcher.Position.Location.IsUnknown; $i++) {
            if ($watcher.Permission -eq 'Denied') { break }
            Start-Sleep -Milliseconds 500
        }
        $location = $watcher.Position.Location
        if ($location.IsUnknown) {
            throw 'Windows gave no location. Turn on Settings > Privacy & security > Location, with "Let desktop apps access your location", or use -City.'
        }
        [pscustomobject]@{ Latitude = $location.Latitude; Longitude = $location.Longitude }
    } finally {
        $watcher.Dispose()
    }
}

function Get-Weather($Settings) {
    $place = if ($Settings.City) { $Settings } else { Get-CurrentPlace }
    $unit = if ($Settings.Fahrenheit) { 'fahrenheit' } else { 'celsius' }
    $url = 'https://api.open-meteo.com/v1/forecast?latitude={0}&longitude={1}&temperature_unit={2}' -f
        (ConvertTo-Invariant $place.Latitude), (ConvertTo-Invariant $place.Longitude), $unit
    $url += '&current=temperature_2m,weather_code,is_day' +
        '&daily=temperature_2m_max,temperature_2m_min&timezone=auto&forecast_days=1'
    $r = Invoke-RestMethod -Uri $url -TimeoutSec 20
    [pscustomobject]@{
        Icon = Get-WeatherIcon $r.current.weather_code ($r.current.is_day -eq 1)
        Temp = [int][math]::Round($r.current.temperature_2m)
        Low  = [int][math]::Round($r.daily.temperature_2m_min[0])
        High = [int][math]::Round($r.daily.temperature_2m_max[0])
        Time = [DateTime]::UtcNow
    }
}

function ConvertTo-SignedByte([int]$Number) {
    [byte]([math]::Max(-128, [math]::Min(127, $Number)) -band 0xFF)
}

function New-Report([DateTime]$LocalTime, $Weather) {
    $report = New-Object byte[] 16
    $report[0] = 0x43
    $report[1] = 1
    $epoch = New-Object DateTime 1970, 1, 1
    $seconds = [uint32][math]::Floor(($LocalTime - $epoch).TotalSeconds)
    [BitConverter]::GetBytes($seconds).CopyTo($report, 2)
    if ($Weather) {
        $minutes = ([DateTime]::UtcNow - $Weather.Time).TotalMinutes
        $report[6] = 1
        $report[7] = $Weather.Icon
        $report[8] = ConvertTo-SignedByte $Weather.Temp
        $report[9] = ConvertTo-SignedByte $Weather.Low
        $report[10] = ConvertTo-SignedByte $Weather.High
        $report[11] = [byte][math]::Max(0, [math]::Min(255, $minutes))
        # The age field stops at 255 minutes. Older weather is not sent; the dongle ages its copy.
        if ($minutes -gt 255) { $report[6] = 0 }
    }
    , $report
}

function Read-Settings {
    if (Test-Path $SettingsFile) { Get-Content $SettingsFile -Raw | ConvertFrom-Json }
}

function Stop-Running {
    $stop = $null
    if ([Threading.EventWaitHandle]::TryOpenExisting($StopEventName, [ref]$stop)) {
        [void]$stop.Set()
        $stop.Dispose()
        # Wait until the running copy has let go of its mutex.
        for ($i = 0; $i -lt 60; $i++) {
            $mutex = $null
            if (-not [Threading.Mutex]::TryOpenExisting($MutexName, [ref]$mutex)) { return }
            $mutex.Dispose()
            Start-Sleep -Milliseconds 500
        }
        throw 'The running copy did not stop. Sign out and in again, then retry.'
    }
}

function Install-Sync {
    $settings = @{ Fahrenheit = [bool]$Fahrenheit }
    if ($City) {
        $url = 'https://geocoding-api.open-meteo.com/v1/search?count=1&name=' + [Uri]::EscapeDataString($City)
        $place = @((Invoke-RestMethod -Uri $url -TimeoutSec 20).results)[0]
        if (-not $place) { throw "City not found: $City" }
        $settings.City = $place.name
        $settings.Latitude = [math]::Round($place.latitude, 1)
        $settings.Longitude = [math]::Round($place.longitude, 1)
        $where = "$($place.name), $($place.country)"
    } else {
        [void](Get-CurrentPlace) # stop here with a clear message if Windows gives no location
        $where = "this PC's current location"
    }

    Stop-Running
    $settings | ConvertTo-Json | Set-Content $SettingsFile -Encoding UTF8

    $link = (New-Object -ComObject WScript.Shell).CreateShortcut($Shortcut)
    $link.TargetPath = "$env:SystemRoot\System32\WindowsPowerShell\v1.0\powershell.exe"
    $link.Arguments = "-NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File `"$PSCommandPath`""
    $link.WindowStyle = 7
    $link.Save()
    Invoke-Item $Shortcut
    "Installed for $where. It is running now and starts at every sign-in."
    'If you move this folder, run -Install again.'
}

function Send-Once {
    $settings = Read-Settings
    $weather = $null
    if ($settings) { $weather = Get-Weather $settings } else { 'Not installed yet (see -Install): sending the time only.' }
    if ($weather) {
        $where = if ($settings.City) { $settings.City } else { 'your location' }
        "Weather for ${where}: $($weather.Temp) now, $($weather.Low) to $($weather.High), icon $($weather.Icon)"
    }
    if ([DongleHid]::Send((New-Report (Get-Date) $weather))) {
        'Sent to the dongle.'
    } else {
        'No dongle found. Is it plugged into this PC, with the new firmware?'
    }
}

function Start-Loop {
    $created = $false
    $mutex = New-Object Threading.Mutex $true, $MutexName, ([ref]$created)
    if (-not $created) { $mutex.Dispose(); return } # already running
    $stop = New-Object Threading.EventWaitHandle $false, 'ManualReset', $StopEventName
    try {
        $settings = Read-Settings
        $weather = $null
        $nextWeather = [DateTime]::MinValue
        do {
            if ($settings -and [DateTime]::UtcNow -ge $nextWeather) {
                try {
                    $weather = Get-Weather $settings
                    $nextWeather = [DateTime]::UtcNow.AddMinutes($WeatherEveryMinutes)
                } catch { # offline or no location: keep the old weather, the dongle shows its age
                    $nextWeather = [DateTime]::UtcNow.AddMinutes($WeatherRetryMinutes)
                }
            }
            [TimeZoneInfo]::ClearCachedData() # notice a changed time zone
            [void][DongleHid]::Send((New-Report ([DateTime]::Now) $weather))
        } until ($stop.WaitOne($SendEverySeconds * 1000))
    } finally {
        $stop.Dispose()
        $mutex.ReleaseMutex()
        $mutex.Dispose()
    }
}

if ($Install) {
    Install-Sync
} elseif ($Uninstall) {
    Stop-Running
    Remove-Item $Shortcut, $SettingsFile -ErrorAction SilentlyContinue
    'Stopped and removed from sign-in.'
} elseif ($Once) {
    Send-Once
} else {
    Start-Loop
}
