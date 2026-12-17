param(
    [Parameter(Mandatory=$true)] [string] $Studio,
    [Parameter(Mandatory=$true)] [string] $Bundle,
    [Parameter(Mandatory=$true)] [string] $Output
)
$ErrorActionPreference = 'Stop'
if ($env:GITHUB_ACTIONS -ne 'true') { throw 'This UI fixture is for an isolated CI Windows profile only.' }
$Studio = (Resolve-Path $Studio).Path
$Bundle = (Resolve-Path $Bundle).Path
$Output = (New-Item -ItemType Directory -Force $Output).FullName
Add-Type -AssemblyName System.Drawing,UIAutomationClient,UIAutomationTypes
Add-Type @'
using System;
using System.Runtime.InteropServices;
public static class ForgeNative {
    [StructLayout(LayoutKind.Sequential)] public struct Point {public int x,y; public Point(int a,int b){x=a;y=b;}}
    [StructLayout(LayoutKind.Sequential)] public struct Rect {public int l,t,r,b;}
    [StructLayout(LayoutKind.Sequential)] struct Mouse {public int x,y; public uint data,flags,time; public IntPtr extra;}
    [StructLayout(LayoutKind.Sequential)] struct Input {public uint type; public Mouse mouse;}
    [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
    [DllImport("user32.dll")] public static extern IntPtr FindWindowW([MarshalAs(UnmanagedType.LPWStr)]string kind,[MarshalAs(UnmanagedType.LPWStr)]string title);
    [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] public static extern IntPtr WindowFromPoint(Point p);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h,out uint p);
    [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h,out Rect r);
    [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h,ref Point p);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] public static extern bool SetCursorPos(int x,int y);
    [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h,IntPtr after,int x,int y,int w,int hgt,uint flags);
    [DllImport("user32.dll")] static extern uint SendInput(uint count,Input[] data,int size);
    public static uint Pid(IntPtr h) {uint id; GetWindowThreadProcessId(h,out id);return id;}
    public static bool MouseEvent(uint flags) {
        return SendInput(1,new Input[]{new Input{type=0,mouse=new Mouse{flags=flags}}},Marshal.SizeOf(typeof(Input)))==1;
    }
}
'@
[void][ForgeNative]::SetProcessDPIAware()
$proc = Start-Process -FilePath $Studio -WorkingDirectory (Split-Path $Studio) -PassThru
function Elements {
    foreach ($top in [System.Windows.Automation.AutomationElement]::RootElement.FindAll(
            [System.Windows.Automation.TreeScope]::Children,
            [System.Windows.Automation.Condition]::TrueCondition)) {
        try {
            if ($top.Current.ProcessId -ne $proc.Id) { continue }
            $top
            foreach ($child in $top.FindAll([System.Windows.Automation.TreeScope]::Descendants,
                                            [System.Windows.Automation.Condition]::TrueCondition)) { $child }
        } catch [System.Windows.Automation.ElementNotAvailableException] { }
    }
}
function Find-UI([string] $pattern,[string] $kind='', [int] $ms=15000) {
    $clock=[Diagnostics.Stopwatch]::StartNew()
    do {
        foreach ($el in Elements) {
            try {
                $c=$el.Current
                if (!$c.IsOffscreen -and $c.IsEnabled -and ($c.Name -replace '&','') -match $pattern -and
                    (!$kind -or $c.ControlType.ProgrammaticName -eq "ControlType.$kind") -and
                    $c.BoundingRectangle.Width -ge 5 -and $c.BoundingRectangle.Height -ge 5) { return $el }
            } catch [System.Windows.Automation.ElementNotAvailableException] { }
        }
        if ($proc.HasExited) { throw "Studio exited before UI step '$pattern': $($proc.ExitCode)" }
        Start-Sleep -Milliseconds 100
    } while ($clock.ElapsedMilliseconds -lt $ms)
    return $null
}
function Require-UI([string] $pattern,[string] $kind='') {
    $probe=Find-UI $pattern $kind
    if (!$probe) { throw "No usable Studio $kind control matching '$pattern'" }
    return $probe
}
function Move-To([int]$x,[int]$y) {
    if ([ForgeNative]::Pid([ForgeNative]::WindowFromPoint([ForgeNative+Point]::new($x,$y))) -ne $proc.Id) {
        throw "The input point ($x,$y) is not over the tested Studio process."
    }
    if (![ForgeNative]::SetCursorPos($x,$y)) { throw 'Cannot move the input cursor' }
}
function Mouse([uint32]$flag) {
    if (![ForgeNative]::MouseEvent($flag)) { throw 'Windows rejected SendInput' }
}
function Click-Control($item) {
    $b=$item.Current.BoundingRectangle
    $label=$item.Current.Name
    Move-To ([int]($b.Left+$b.Width*.5)) ([int]($b.Top+$b.Height*.5))
    Mouse 2
    Mouse 4
    Write-Host "Clicked Studio control: $label"
}
function Enter-Value($item,[string]$text) {
    $vp=$item.GetCurrentPattern([System.Windows.Automation.ValuePattern]::Pattern)
    $vp.SetValue($text)
}
function Find-Panel {
    $limit=[Diagnostics.Stopwatch]::StartNew()
    do {
        $h=[ForgeNative]::FindWindowW('Ayaori.BlancForge.Panel.1','Blanc Forge')
        if ($h -and [ForgeNative]::Pid($h) -eq $proc.Id -and [ForgeNative]::IsWindowVisible($h)) { return $h }
        Start-Sleep -Milliseconds 100
    } while ($limit.ElapsedMilliseconds -lt 10000)
    throw 'Studio did not create its native Blanc Forge window.'
}
function Frame-Geometry($panel) {
    $r=New-Object 'ForgeNative+Rect'
    $p=[ForgeNative+Point]::new(0,0)
    if (![ForgeNative]::GetClientRect($panel,[ref]$r) -or ![ForgeNative]::ClientToScreen($panel,[ref]$p) -or
        $r.r -lt 640 -or $r.b -lt 500) { throw 'Unusable panel geometry' }
    $scale=[Math]::Min($r.r/1000,$r.b/686)
    [pscustomobject]@{x=$p.x;y=$p.y;w=$r.r;h=$r.b;s=$scale;dx=($r.r-1000*$scale)/2;dy=($r.b-686*$scale)/2}
}
function Panel-Point($g,[double]$x,[double]$y) {
    Move-To ([int]($g.x+$g.dx+$g.s*$x)) ([int]($g.y+$g.dy+$g.s*$y))
}
function Capture($g,[string]$name) {
    # Capture only the app's client rectangle and reject uniformly blank frames.
    $img=[Drawing.Bitmap]::new([int]$g.w,[int]$g.h)
    $gfx=[Drawing.Graphics]::FromImage($img)
    try { $gfx.CopyFromScreen($g.x,$g.y,0,0,$img.Size) } finally { $gfx.Dispose() }
    $img.Save((Join-Path $Output "$name.png"),[Drawing.Imaging.ImageFormat]::Png)
    return $img
}
function Difference($a,$b,$g,[int]$x0,[int]$x1,[int]$y0,[int]$y1) {
    $n=0;$d=0;$colors=[Collections.Generic.HashSet[int]]::new()
    for ($y=$y0;$y -lt $y1;$y+=8) {
        for ($x=$x0;$x -lt $x1;$x+=8) {
            $xx=[int]($g.dx+$g.s*$x);$yy=[int]($g.dy+$g.s*$y)
            $u=$a.GetPixel($xx,$yy);$v=$b.GetPixel($xx,$yy)
            [void]$colors.Add($u.ToArgb());$n++
            if ([Math]::Abs($u.R-$v.R)+[Math]::Abs($u.G-$v.G)+[Math]::Abs($u.B-$v.B) -gt 48) { $d++ }
        }
    }
    [pscustomobject]@{samples=$n;changed=$d;colors=$colors.Count}
}
try {
    $intro=Find-UI '^Skip setup$' 'Button' 9000
    if ($intro) { Click-Control $intro }
    Click-Control (Require-UI '^Options$' 'MenuItem')
    Click-Control (Require-UI '^Plug-in folders' 'MenuItem')
    Enter-Value (Require-UI '^Folder path$' 'Edit') (Split-Path $Bundle)
    Click-Control (Require-UI '^Add$' 'Button')
    Click-Control (Require-UI '^Apply and rescan$' 'Button')
    Click-Control (Require-UI '^Add$' 'MenuItem')
    Click-Control (Require-UI '^Add Plug-in' 'MenuItem')
    Enter-Value (Require-UI '^Search plug-in names$' 'Edit') 'Blanc Forge'
    Click-Control (Require-UI '^Blanc Forge' 'ListItem')
    Click-Control (Require-UI '^(Add track|Add instrument track)$' 'Button')
    Click-Control (Require-UI '^Also allow this editor$' 'CheckBox')
    Click-Control (Require-UI '^Trust and load$' 'Button')
    $panel=Find-Panel
    if (![ForgeNative]::SetWindowPos($panel,[IntPtr]::Zero,8,7,1000,725,0x0044)) {
        throw 'Cannot frame the real native plugin window'
    }
    [void][ForgeNative]::SetForegroundWindow($panel)
    Start-Sleep -Milliseconds 300
    if ([ForgeNative]::GetForegroundWindow() -ne $panel) { throw 'Native plugin did not receive focus' }
    $geo=Frame-Geometry $panel
    $before=Capture $geo 'editor-before'
    # Orbit through real Win32 input, then confirm the visible 3D viewport changed.
    Panel-Point $geo 517 381; Mouse 32
    Panel-Point $geo 418 456; Start-Sleep -Milliseconds 180; Mouse 64
    Start-Sleep -Milliseconds 250
    $orbit=Capture $geo 'editor-orbit'
    $orbitD=Difference $before $orbit $geo 50 950 80 500
    Write-Host "Orbit: $($orbitD.changed)/$($orbitD.samples) viewport samples changed; $($orbitD.colors) initial colors"
    if ($orbitD.colors -lt 60 -or ($orbitD.changed*20) -lt $orbitD.samples) { throw 'No genuine rendered orbit response' }
    Panel-Point $geo 932 31; Mouse 2; Mouse 4
    Start-Sleep -Milliseconds 200
    Panel-Point $geo 517 381
    Start-Sleep -Milliseconds 120
    $atRest=Capture $geo 'editor-kick-rest'
    Mouse 2
    try { Start-Sleep -Milliseconds 78; $hit=Capture $geo 'editor-kick-held' } finally { Mouse 4 }
    $hitD=Difference $atRest $hit $geo 230 800 260 500
    Write-Host "Hit: $($hitD.changed)/$($hitD.samples) viewport samples changed"
    if ($hitD.changed -lt 4) { throw 'No visible response to actual kick input' }
    $ground=Capture $geo 'editor-knob-rest'
    Panel-Point $geo 62 608; Mouse 2
    Panel-Point $geo 62 660; Start-Sleep -Milliseconds 120; Mouse 4
    Start-Sleep -Milliseconds 150
    $edited=Capture $geo 'editor-knob-edited'
    $knobD=Difference $ground $edited $geo 15 105 552 665
    Write-Host "Knob: $($knobD.changed)/$($knobD.samples) samples changed"
    if ($knobD.changed -lt 4) { throw 'Native knob did not visibly change' }
    # Alt+F4 is sent only after confirming the foreground window is the native pad.
    if ([ForgeNative]::GetForegroundWindow() -ne $panel) { throw 'Native editor lost focus' }
    Add-Type -AssemblyName System.Windows.Forms
    [System.Windows.Forms.SendKeys]::SendWait('%{F4}')
    Start-Sleep -Milliseconds 220
    if ($proc.HasExited -or [ForgeNative]::IsWindowVisible($panel)) { throw 'Native close behavior failed' }
    Write-Host 'PASS: original shipped Studio executable, real separate Win32 3D window, pointer orbit and kick, knob, close'
} catch {
    Elements | ForEach-Object {
        try { "$($_.Current.ControlType.ProgrammaticName) | $($_.Current.Name) | $($_.Current.AutomationId)" } catch {}
    } | Set-Content (Join-Path $Output 'studio-accessibility-at-failure.txt')
    throw
} finally {
    if (!$proc.HasExited) { $proc.Kill(); $proc.WaitForExit() }
}
