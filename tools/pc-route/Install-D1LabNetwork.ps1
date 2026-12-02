<#
.SYNOPSIS
  One-time, administrator: adds the Microsoft KM-TEST Loopback Adapter (if missing) and then runs
  D1 Reimagined's own lab-network setup (tools\ps4_setup\d1-lab-net.ps1 -Mode apply), unmodified.
.DESCRIPTION
  The adapter is added the way devcon.exe / the Add Hardware wizard do it: create a root-enumerated
  device with hardware id *MSLOOP and install Windows' inbox driver C:\Windows\INF\netloop.inf.
  It is a virtual adapter; nothing on it leaves the PC.

  d1-lab-net.ps1 then renames it "D1 Lab", gives it 10.77.0.2/24 (no gateway), points the D1 host
  names in the hosts file at 10.77.0.2 (after backing the file up), and blocks the emulator from
  every address except 10.77.0.0/24. Undo with Disable-D1LabNetwork.cmd; remove the adapter in
  Device Manager (Network adapters > D1 Lab > Uninstall device).

  A transcript is written to gamedata\d1r-staging\lab-network-setup.log.
.EXAMPLE
  Start-Process powershell -Verb RunAs -ArgumentList '-NoProfile -ExecutionPolicy Bypass -File tools\pc-route\Install-D1LabNetwork.ps1'
#>
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$log = Join-Path $root 'gamedata\d1r-staging\lab-network-setup.log'
New-Item -ItemType Directory -Force (Split-Path $log) | Out-Null
Start-Transcript -LiteralPath $log -Force | Out-Null
try {
    $admin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole(
        [Security.Principal.WindowsBuiltInRole]::Administrator)
    if (-not $admin) { throw 'Run this as administrator.' }

    $pattern = 'Microsoft KM-TEST Loopback Adapter*'
    if (Get-NetAdapter -IncludeHidden | Where-Object { $_.InterfaceDescription -like $pattern }) {
        Write-Host 'Loopback adapter already present.'
    } else {
        Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class PbLoopback {
    [StructLayout(LayoutKind.Sequential)]
    public struct SP_DEVINFO_DATA { public uint cbSize; public Guid ClassGuid; public uint DevInst; public IntPtr Reserved; }
    [DllImport("setupapi.dll", SetLastError = true, CharSet = CharSet.Unicode)]
    static extern bool SetupDiGetINFClassW(string inf, out Guid classGuid, System.Text.StringBuilder className, int size, out int required);
    [DllImport("setupapi.dll", SetLastError = true)]
    static extern IntPtr SetupDiCreateDeviceInfoList(ref Guid classGuid, IntPtr hwnd);
    [DllImport("setupapi.dll", SetLastError = true, CharSet = CharSet.Unicode)]
    static extern bool SetupDiCreateDeviceInfoW(IntPtr set, string name, ref Guid classGuid, string desc, IntPtr hwnd, uint flags, ref SP_DEVINFO_DATA data);
    [DllImport("setupapi.dll", SetLastError = true)]
    static extern bool SetupDiSetDeviceRegistryPropertyW(IntPtr set, ref SP_DEVINFO_DATA data, uint property, byte[] buffer, uint size);
    [DllImport("setupapi.dll", SetLastError = true)]
    static extern bool SetupDiCallClassInstaller(uint fn, IntPtr set, ref SP_DEVINFO_DATA data);
    [DllImport("setupapi.dll", SetLastError = true)]
    static extern bool SetupDiDestroyDeviceInfoList(IntPtr set);
    [DllImport("newdev.dll", SetLastError = true, CharSet = CharSet.Unicode)]
    static extern bool UpdateDriverForPlugAndPlayDevicesW(IntPtr hwnd, string hardwareId, string inf, uint flags, out bool reboot);

    public static bool Install(string inf, string hardwareId) {
        Guid g; int req; var name = new System.Text.StringBuilder(64);
        if (!SetupDiGetINFClassW(inf, out g, name, name.Capacity, out req)) throw new System.ComponentModel.Win32Exception();
        IntPtr set = SetupDiCreateDeviceInfoList(ref g, IntPtr.Zero);
        if (set == new IntPtr(-1)) throw new System.ComponentModel.Win32Exception();
        try {
            var d = new SP_DEVINFO_DATA(); d.cbSize = (uint)Marshal.SizeOf(typeof(SP_DEVINFO_DATA));
            if (!SetupDiCreateDeviceInfoW(set, name.ToString(), ref g, null, IntPtr.Zero, 1 /*DICD_GENERATE_ID*/, ref d))
                throw new System.ComponentModel.Win32Exception();
            byte[] id = System.Text.Encoding.Unicode.GetBytes(hardwareId + "\0\0");
            if (!SetupDiSetDeviceRegistryPropertyW(set, ref d, 1 /*SPDRP_HARDWAREID*/, id, (uint)id.Length))
                throw new System.ComponentModel.Win32Exception();
            if (!SetupDiCallClassInstaller(0x19 /*DIF_REGISTERDEVICE*/, set, ref d)) throw new System.ComponentModel.Win32Exception();
        } finally { SetupDiDestroyDeviceInfoList(set); }
        bool reboot;
        if (!UpdateDriverForPlugAndPlayDevicesW(IntPtr.Zero, hardwareId, inf, 1 /*INSTALLFLAG_FORCE*/, out reboot))
            throw new System.ComponentModel.Win32Exception();
        return reboot;
    }
}
'@
        Write-Host 'Adding Microsoft KM-TEST Loopback Adapter (inbox driver netloop.inf)...'
        $reboot = [PbLoopback]::Install("$env:SystemRoot\INF\netloop.inf", '*MSLOOP')
        if ($reboot) { Write-Host 'Windows says a restart is needed to finish the driver install.' -ForegroundColor Yellow }
        $deadline = (Get-Date).AddSeconds(30)
        while (-not (Get-NetAdapter -IncludeHidden | Where-Object { $_.InterfaceDescription -like $pattern })) {
            if ((Get-Date) -gt $deadline) { throw 'Adapter was installed but did not appear within 30 s.' }
            Start-Sleep -Milliseconds 500
        }
        Write-Host 'Loopback adapter added.' -ForegroundColor Green
    }

    # Name the paths directly, in case the elevated account has a different %APPDATA%.
    $env:D1_ROOT = Join-Path $root 'gamedata\d1r-root'
    $env:D1_SHADPS4 = Join-Path $root 'build\shadps4'
    # Upstream's script ends with Read-Host; answer it so this window can report and close.
    function Read-Host { param([string]$Prompt) }
    & (Join-Path $root 'third_party\d1reimagined-source\tools\ps4_setup\d1-lab-net.ps1') -Mode apply
    Write-Host 'Lab network setup finished.' -ForegroundColor Green
} catch {
    Write-Host "FAILED: $($_.Exception.Message)" -ForegroundColor Red
    $global:LASTEXITCODE = 1
} finally {
    Stop-Transcript | Out-Null
}
