# Keys the backgrounds out of the Gemini UI JPGs and writes transparent PNGs to Tools/ui_png.
# Then import them with Tools/Import-UiArt.py. Safe to run again: PNGs are overwritten.
param(
    [string]$Source = "$env:USERPROFILE\Downloads\DEVOUR_UI_Gemini_fullsize",
    # Gemini's 2928x352 on-screen versions of four banners whose full-size JPGs are smeared
    [string]$Previews = "$env:USERPROFILE\Downloads\DEVOUR_UI_previews"
)
$ErrorActionPreference = 'Stop'
Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;

public static class UiKey
{
    public static byte[] Load(string path, out int w, out int h)
    {
        using (var src = new Bitmap(path))
        {
            w = src.Width; h = src.Height;
            var d = src.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
            var px = new byte[w * h * 4];
            Marshal.Copy(d.Scan0, px, 0, px.Length);
            src.UnlockBits(d);
            return px;
        }
    }

    static int Max(byte[] p, int i) { return Math.Max(p[i * 4], Math.Max(p[i * 4 + 1], p[i * 4 + 2])); }
    static int Min(byte[] p, int i) { return Math.Min(p[i * 4], Math.Min(p[i * 4 + 1], p[i * 4 + 2])); }

    // white silhouette art: brightness becomes alpha, colour becomes pure white so it can be tinted
    public static void Mono(byte[] p)
    {
        for (int i = 0; i < p.Length / 4; i++)
        {
            int a = Ramp(Max(p, i), 8, 247);
            p[i * 4] = p[i * 4 + 1] = p[i * 4 + 2] = 255;
            p[i * 4 + 3] = (byte)a;
        }
    }

    // bright art on black: every near-black pixel goes, including letter counters
    public static void Luma(byte[] p, int lo, int hi)
    {
        for (int i = 0; i < p.Length / 4; i++) p[i * 4 + 3] = (byte)Ramp(Max(p, i), lo, hi);
    }

    static int Ramp(int v, int lo, int hi)
    {
        if (v <= lo) return 0;
        if (v >= hi) return 255;
        return (v - lo) * 255 / (hi - lo);
    }

    // removes background connected to the image border, so dark panel interiors survive.
    // white: also treat near-white as background. holes: also clear enclosed pure-black areas of at least this many pixels.
    public static void Flood(byte[] p, int w, int h, int black, bool white, int holes, bool keepFace)
    {
        int n = w * h;
        var bg = new bool[n];
        var seen = new bool[n];
        var q = new Queue<int>();
        Func<int, bool> isBg = i => Max(p, i) <= black || (white && Min(p, i) >= 215);
        Action<int> push = i => { if (!seen[i] && isBg(i)) { seen[i] = true; bg[i] = true; q.Enqueue(i); } };
        for (int x = 0; x < w; x++) { push(x); push((h - 1) * w + x); }
        for (int y = 0; y < h; y++) { push(y * w); push(y * w + w - 1); }
        while (q.Count > 0)
        {
            int i = q.Dequeue(), x = i % w, y = i / w;
            if (x > 0) push(i - 1);
            if (x < w - 1) push(i + 1);
            if (y > 0) push(i - w);
            if (y < h - 1) push(i + w);
        }
        if (holes > 0)
        {
            var comp = new List<int>();
            for (int s = 0; s < n; s++)
            {
                if (seen[s] || Max(p, s) > 5) continue;
                comp.Clear(); seen[s] = true; q.Enqueue(s);
                while (q.Count > 0)
                {
                    int i = q.Dequeue(), x = i % w, y = i / w;
                    comp.Add(i);
                    int[] nb = { x > 0 ? i - 1 : -1, x < w - 1 ? i + 1 : -1, y > 0 ? i - w : -1, y < h - 1 ? i + w : -1 };
                    foreach (int j in nb) if (j >= 0 && !seen[j] && Max(p, j) <= 5) { seen[j] = true; q.Enqueue(j); }
                }
                double cx = 0, cy = 0;
                foreach (int i in comp) { cx += i % w; cy += i / w; }
                cx /= comp.Count * (double)w; cy /= comp.Count * (double)h;
                // the eyes and wounds of a mask are pure black too, but they are part of the art
                bool face = keepFace && cx > 0.34 && cx < 0.66 && cy > 0.25 && cy < 0.70;
                if (comp.Count >= holes && !face) foreach (int i in comp) bg[i] = true;
            }
        }
        // a white background leaves a pale fringe, so eat two pixels into the art
        if (white)
        {
            for (int pass = 0; pass < 2; pass++)
            {
                var grow = (bool[])bg.Clone();
                for (int y = 1; y < h - 1; y++)
                    for (int x = 1; x < w - 1; x++)
                    {
                        int i = y * w + x;
                        if (!bg[i] && Min(p, i) > 90 && (bg[i - 1] || bg[i + 1] || bg[i - w] || bg[i + w])) grow[i] = true;
                    }
                bg = grow;
            }
        }
        // 3x3 feather on the inside of the cut
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++)
            {
                int i = y * w + x, a = 0;
                if (!bg[i])
                {
                    int solid = 0, total = 0;
                    for (int dy = -1; dy <= 1; dy++)
                        for (int dx = -1; dx <= 1; dx++)
                        {
                            int xx = x + dx, yy = y + dy;
                            if (xx < 0 || yy < 0 || xx >= w || yy >= h) continue;
                            total++; if (!bg[yy * w + xx]) solid++;
                        }
                    a = 255 * solid / total;
                }
                p[i * 4 + 3] = (byte)a;
            }
    }

    // clears white left enclosed by the art, such as the gaps inside chain links
    public static void DropWhite(byte[] p)
    {
        for (int i = 0; i < p.Length / 4; i++) if (Min(p, i) >= 225) p[i * 4 + 3] = 0;
    }

    // paints everything above row top, and every pixel in the lo..hi brightness range, white
    public static void Backing(byte[] p, int w, int top, int lo, int hi)
    {
        for (int i = 0; i < p.Length / 4; i++)
        {
            int v = Max(p, i);
            if (i / w < top || (v >= lo && v <= hi)) p[i * 4] = p[i * 4 + 1] = p[i * 4 + 2] = 255;
        }
    }

    // bounding box of visible pixels as {left, top, right, bottom}
    public static int[] Bounds(byte[] p, int w, int h)
    {
        int l = w, t = h, r = -1, b = -1;
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++)
                if (p[(y * w + x) * 4 + 3] > 12)
                {
                    if (x < l) l = x; if (x > r) r = x; if (y < t) t = y; if (y > b) b = y;
                }
        return new[] { l, t, r, b };
    }

    public static void Save(byte[] p, int w, int h, int l, int t, int r, int b, string path)
    {
        using (var bmp = new Bitmap(w, h, PixelFormat.Format32bppArgb))
        {
            var d = bmp.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.WriteOnly, PixelFormat.Format32bppArgb);
            Marshal.Copy(p, 0, d.Scan0, p.Length);
            bmp.UnlockBits(d);
            using (var cut = bmp.Clone(new Rectangle(l, t, r - l + 1, b - t + 1), PixelFormat.Format32bppArgb))
                cut.Save(path, ImageFormat.Png);
        }
    }
}
'@

# source file (without .jpg) | output name | key mode | crop group (images in a group share one crop so states line up)
# Left out on purpose: the two style boards. Names ending in .png come from $Previews.
$main = @'
02_T_Menu_Background|T_Menu_Background|opaque|
03_T_Menu_Logo|T_Menu_Logo|luma|logo
04_T_Menu_Logo_Mono|T_Menu_Logo_Mono|mono|logo
05_T_Btn_Normal|T_Btn_Normal|flood|btn
06_T_Btn_Hover|T_Btn_Hover|flood|btn
07_T_Btn_Pressed|T_Btn_Pressed|flood|btn
08_T_Btn_Disabled|T_Btn_Disabled|flood|btn
09_T_Menu_Panel|T_Menu_Panel|flood|
10_T_LevelCard_Open|T_LevelCard_Open|flood|level
11_T_LevelCard_Locked|T_LevelCard_Locked|flood|level
12_T_Divider|T_Divider|divider|
13_T_Key_Frame|T_Key_Frame|flood|
14_T_Lore_Card_Frame|T_Lore_Card_Frame|flood|
15_T_Lore_Backdrop|T_Lore_Backdrop|opaque|
16_T_Lore_Toast_Frame.png|T_Lore_Toast_Frame|toast|
17_T_Lore_Level_Wake|T_Lore_Level_Wake|opaque|
18_T_Lore_Level_Garrison|T_Lore_Level_Garrison|opaque|
19_T_Lore_Level_Sepulchre|T_Lore_Level_Sepulchre|opaque|
20_T_Lore_Sigil_Cleave|T_Lore_Sigil_Cleave|holes|cleave
21_T_Lore_Sigil_Cleave_White|T_Lore_Sigil_Cleave_White|mono|cleave
22_T_Lore_Sigil_Feast|T_Lore_Sigil_Feast|holes|feast
23_T_Lore_Sigil_Feast_White|T_Lore_Sigil_Feast_White|mono|feast
24_T_Lore_Sigil_Quake|T_Lore_Sigil_Quake|holes|quake
25_T_Lore_Sigil_Quake_White|T_Lore_Sigil_Quake_White|mono|quake
26_T_Lore_Sigil_Carapace|T_Lore_Sigil_Carapace|holes|carapace
27_T_Lore_Sigil_Carapace_White|T_Lore_Sigil_Carapace_White|mono|carapace
28_T_Lore_Sigil_Base|T_Lore_Sigil_Base|mask|base
29_T_Lore_Sigil_Base_White|T_Lore_Sigil_Base_White|mono|base
30_T_Lore_Boss_Mask_Whole|T_Lore_Boss_Mask_Whole|mask|mask
31_T_Lore_Boss_Mask_Broken|T_Lore_Boss_Mask_Broken|mask|mask
32_Red_Backdrop_name_unconfirmed|T_Backdrop_Red|opaque|
33_T_Death_Title_Plate|T_Death_Title_Plate|flood|
34_T_Banner_Boss.png|T_Banner_Boss|white|
35_T_Banner_Victory|T_Banner_Victory|white|
36_T_Banner_RankUp.png|T_Banner_RankUp|white|
37_T_Popup_Tutorial_Frame|T_Popup_Tutorial_Frame|flood|
38_T_Popup_Tooltip_Frame|T_Popup_Tooltip_Frame|flood|
39_T_Prompt_Interact|T_Prompt_Interact|flood|
40_T_Wave_Banner|T_Wave_Banner|white|
41_T_Cursor|T_Cursor|flood|
'@
$alt = @'
02_T_Menu_Background|T_Alt_Menu_Background|opaque|
03_T_Menu_Logo|T_Alt_Menu_Logo|luma|logo
04_T_Menu_Logo_Mono|T_Alt_Menu_Logo_Mono|mono|logo
05_T_Btn_Normal|T_Alt_Btn_Normal|flood|btn
06_T_Btn_Hover|T_Alt_Btn_Hover|flood|btn
07_T_Btn_Pressed|T_Alt_Btn_Pressed|flood|btn
08_T_Btn_Disabled|T_Alt_Btn_Disabled|flood|btn
09_T_Menu_Panel|T_Alt_Menu_Panel|flood|
10_T_LevelCard_Open|T_Alt_LevelCard_Open|white|
11_T_LevelCard_Locked.png|T_Alt_LevelCard_Locked|chain|
'@

$outRoot = Join-Path $PSScriptRoot 'ui_png'
$items = @()
foreach ($set in @(@{ Dir = 'DEVOUR_UI_Art_Production'; Out = $outRoot; List = $main },
                   @{ Dir = 'DEVOUR_UI_Production'; Out = (Join-Path $outRoot 'AltStyle'); List = $alt })) {
    New-Item -ItemType Directory -Force $set.Out | Out-Null
    foreach ($line in ($set.List -split "`r?`n" | Where-Object { $_ })) {
        $f = $line.Split('|')
        $group = if ($f[3]) { "$($set.Dir)/$($f[3])" } else { "$($set.Dir)/$($f[1])" }
        $in = if ($f[0].EndsWith('.png')) { Join-Path $Previews "$($set.Dir)\$($f[0])" } else { Join-Path $Source "$($set.Dir)\$($f[0]).jpg" }
        $items += [pscustomobject]@{ In = $in; Out = (Join-Path $set.Out "$($f[1]).png"); Mode = $f[2]; Group = $group }
    }
}

foreach ($g in ($items | Group-Object Group)) {
    $done = @()
    foreach ($it in $g.Group) {
        $w = 0; $h = 0
        $p = [UiKey]::Load($it.In, [ref]$w, [ref]$h)
        switch ($it.Mode) {
            'mono'    { [UiKey]::Mono($p) }
            'luma'    { [UiKey]::Luma($p, 6, 30) }
            'flood'   { [UiKey]::Flood($p, $w, $h, 7, $false, 0, $false) }
            'holes'   { [UiKey]::Flood($p, $w, $h, 7, $false, 400, $false) }
            'mask'    { [UiKey]::Flood($p, $w, $h, 7, $false, 400, $true) }
            'white'   { [UiKey]::Flood($p, $w, $h, 7, $true, 0, $false) }
            'divider' { [UiKey]::Flood($p, $w, $h, 19, $false, 0, $false) }
            'chain'   { [UiKey]::Flood($p, $w, $h, 7, $true, 0, $false); [UiKey]::DropWhite($p) }
            'toast'   {
                # flat grey backing under a black strip: paint both white in a copy, key the copy, keep its alpha
                $c = [UiKey]::Load($it.In, [ref]$w, [ref]$h)
                [UiKey]::Backing($c, $w, 98, 72, 115)
                [UiKey]::Flood($c, $w, $h, 0, $true, 0, $false)
                for ($i = 3; $i -lt $p.Length; $i += 4) { $p[$i] = $c[$i] }
            }
        }
        $box = if ($it.Mode -eq 'opaque') { @(0, 0, ($w - 1), ($h - 1)) } else { [UiKey]::Bounds($p, $w, $h) }
        $done += [pscustomobject]@{ Item = $it; Px = $p; W = $w; H = $h; Box = $box }
    }
    $l = ($done | ForEach-Object { $_.Box[0] } | Measure-Object -Minimum).Minimum
    $t = ($done | ForEach-Object { $_.Box[1] } | Measure-Object -Minimum).Minimum
    $r = ($done | ForEach-Object { $_.Box[2] } | Measure-Object -Maximum).Maximum
    $b = ($done | ForEach-Object { $_.Box[3] } | Measure-Object -Maximum).Maximum
    foreach ($d in $done) {
        $L2 = [Math]::Max(0, $l - 4); $T2 = [Math]::Max(0, $t - 4)
        $R2 = [Math]::Min($d.W - 1, $r + 4); $B2 = [Math]::Min($d.H - 1, $b + 4)
        [UiKey]::Save($d.Px, $d.W, $d.H, $L2, $T2, $R2, $B2, $d.Item.Out)
        "{0,-34} {1,-8} {2}x{3}" -f (Split-Path $d.Item.Out -Leaf), $d.Item.Mode, ($R2 - $L2 + 1), ($B2 - $T2 + 1)
    }
}
"wrote $($items.Count) PNGs to $outRoot"

# slate sizes a 9-slice border from the texture's own pixels, so the frames the widgets stretch need a copy
# at on-screen height (1080p). the full-size originals stay as they are.
$sliceHeights = [ordered]@{
    T_Btn_Normal = 88; T_Btn_Hover = 88; T_Btn_Pressed = 88; T_Btn_Disabled = 88
    T_LevelCard_Open = 96; T_LevelCard_Locked = 96
    T_Menu_Panel = 560; T_Lore_Card_Frame = 480; T_Lore_Toast_Frame = 110; T_Popup_Tutorial_Frame = 440
}
$sliceDir = Join-Path $outRoot 'Slices'
New-Item -ItemType Directory -Force $sliceDir | Out-Null
foreach ($name in $sliceHeights.Keys) {
    $src = [System.Drawing.Image]::FromFile((Join-Path $outRoot "$name.png"))
    $height = $sliceHeights[$name]
    $width = [int][Math]::Round($src.Width * $height / $src.Height)
    $bmp = New-Object System.Drawing.Bitmap $width, $height, ([System.Drawing.Imaging.PixelFormat]::Format32bppPArgb)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.InterpolationMode = 'HighQualityBicubic'; $g.PixelOffsetMode = 'HighQuality'
    $wrap = New-Object System.Drawing.Imaging.ImageAttributes
    $wrap.SetWrapMode('TileFlipXY')
    $g.DrawImage($src, (New-Object System.Drawing.Rectangle 0, 0, $width, $height), 0, 0, $src.Width, $src.Height, 'Pixel', $wrap)
    $bmp.Save((Join-Path $sliceDir "${name}_9s.png"), [System.Drawing.Imaging.ImageFormat]::Png)
    $g.Dispose(); $bmp.Dispose(); $src.Dispose()
}
"wrote $($sliceHeights.Count) screen-sized 9-slice copies to $sliceDir"

# HUD sized sigils and panel frame, made from the PNGs above
& "$PSScriptRoot\Make-HudArt.ps1"
