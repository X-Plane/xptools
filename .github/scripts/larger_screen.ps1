# Gives the runner a screen of up to 1920 x 1080, as some windows of the tests don't fit on 1024 x 768. Always says what size it is in the end,
# and never fails: the tests that need more room then say that they were not run.
$ErrorActionPreference = 'Continue'
$notes = @()

try {
	Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class Display {
	[StructLayout(LayoutKind.Sequential, CharSet = CharSet.Ansi)]
	public struct DEVMODE {
		[MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string dmDeviceName;
		public short dmSpecVersion, dmDriverVersion, dmSize, dmDriverExtra;
		public int dmFields, dmPositionX, dmPositionY, dmDisplayOrientation, dmDisplayFixedOutput;
		public short dmColor, dmDuplex, dmYResolution, dmTTOption, dmCollate;
		[MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string dmFormName;
		public short dmLogPixels;
		public int dmBitsPerPel, dmPelsWidth, dmPelsHeight, dmDisplayFlags, dmDisplayFrequency;
		public int dmICMMethod, dmICMIntent, dmMediaType, dmDitherType, dmReserved1, dmReserved2, dmPanningWidth, dmPanningHeight;
	}
	[DllImport("user32.dll", CharSet = CharSet.Ansi)] static extern bool EnumDisplaySettingsA(string device, int mode, ref DEVMODE dm);
	[DllImport("user32.dll", CharSet = CharSet.Ansi)] static extern int ChangeDisplaySettingsA(ref DEVMODE dm, int flags);
	static DEVMODE New() { DEVMODE dm = new DEVMODE(); dm.dmSize = (short) Marshal.SizeOf(typeof(DEVMODE)); return dm; }
	public static string Size() {
		DEVMODE dm = New();
		return EnumDisplaySettingsA(null, -1, ref dm) ? dm.dmPelsWidth + " x " + dm.dmPelsHeight : "unknown";
	}
	public static string UseLargest() {
		DEVMODE best = New(), dm = New();
		int count = 0;
		for (; EnumDisplaySettingsA(null, count, ref dm); ++count)
			if (dm.dmPelsWidth <= 1920 && dm.dmPelsHeight <= 1080 && dm.dmPelsWidth * dm.dmPelsHeight > best.dmPelsWidth * best.dmPelsHeight) best = dm;
		if (best.dmPelsWidth == 0) return count + " modes, none fits";
		return count + " modes, the largest is " + best.dmPelsWidth + " x " + best.dmPelsHeight + ", setting it gave " + ChangeDisplaySettingsA(ref best, 0);
	}
}
'@ -ErrorAction Stop
} catch { $notes += "no access to the display settings: $_" }

try { Set-DisplayResolution -Width 1920 -Height 1080 -Force -ErrorAction Stop | Out-Null; Start-Sleep 2 }
catch { $notes += "Set-DisplayResolution: $_" }

$size = 'unknown'
try {
	if ([Display]::Size() -ne '1920 x 1080') { $notes += [Display]::UseLargest(); Start-Sleep 2 }
	$size = [Display]::Size()
} catch { $notes += "$_" }

$text = (@("the screen is $size") + $notes) -join '; '
$text = $text -replace '%', '%25' -replace "`r", '' -replace "`n", '%0A'
Write-Host "::notice title=screen::$text"
exit 0
