# Makes the HUD sized art in Tools/ui_png:
#  - copies of the lore sigils. The full size textures have no mips, so they shimmer at HUD size
#  - the Gemini T_HUD_* images, with their backgrounds keyed out. Save them under their texture names
#    (T_HUD_Bar_Frame.png and so on) in the -HudSource folder. Missing ones are skipped
#  - the T_Icon_* form icons from the same folder, white on black turned into white on transparent
# Run after Tools/Key-UiArt.ps1, then import with Tools/Import-UiArt.py. Safe to run again: PNGs are overwritten.
param(
    [string]$HudSource = "$env:USERPROFILE\Downloads\DEVOUR_UI_HUD"
)
$ErrorActionPreference = 'Stop'
Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;

public static class HudKey
{
    // white silhouette on black: brightness becomes alpha and the colour pure white, so the HUD can tint it
    public static Bitmap Mono(string path)
    {
        int w, h; byte[] p;
        using (var src = new Bitmap(path))
        {
            w = src.Width; h = src.Height;
            var d = src.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
            p = new byte[w * h * 4];
            Marshal.Copy(d.Scan0, p, 0, p.Length);
            src.UnlockBits(d);
        }
        int l = w, t = h, r = 0, b = 0;
        for (int i = 0; i < w * h; i++)
        {
            int max = Math.Max(p[i * 4], Math.Max(p[i * 4 + 1], p[i * 4 + 2]));
            // an image that already has transparency keeps it
            int a = Math.Min((int)p[i * 4 + 3], max <= 24 ? 0 : max >= 232 ? 255 : (max - 24) * 255 / 208);
            p[i * 4] = p[i * 4 + 1] = p[i * 4 + 2] = 255;
            p[i * 4 + 3] = (byte)a;
            if (a < 128) continue;
            int x = i % w, y = i / w;
            l = Math.Min(l, x); r = Math.Max(r, x); t = Math.Min(t, y); b = Math.Max(b, y);
        }
        using (var full = new Bitmap(w, h, PixelFormat.Format32bppArgb))
        {
            var o = full.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.WriteOnly, PixelFormat.Format32bppArgb);
            Marshal.Copy(p, 0, o.Scan0, p.Length);
            full.UnlockBits(o);
            return full.Clone(new Rectangle(l, t, r - l + 1, b - t + 1), PixelFormat.Format32bppPArgb);
        }
    }

    // clears the background connected to the image border (and to the middle, for rings), then trims to what is left
    public static Bitmap Key(string path, bool white, bool middle, bool crop)
    {
        int w, h; byte[] p;
        using (var src = new Bitmap(path))
        {
            w = src.Width; h = src.Height;
            var d = src.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
            p = new byte[w * h * 4];
            Marshal.Copy(d.Scan0, p, 0, p.Length);
            src.UnlockBits(d);
        }
        var bg = new bool[w * h];
        var q = new Queue<int>();
        Action<int> push = i =>
        {
            if (bg[i]) return;
            int max = Math.Max(p[i * 4], Math.Max(p[i * 4 + 1], p[i * 4 + 2]));
            int min = Math.Min(p[i * 4], Math.Min(p[i * 4 + 1], p[i * 4 + 2]));
            if (white ? min >= 200 : max <= 10) { bg[i] = true; q.Enqueue(i); }
        };
        for (int x = 0; x < w; x++) { push(x); push((h - 1) * w + x); }
        for (int y = 0; y < h; y++) { push(y * w); push(y * w + w - 1); }
        if (middle) push(h / 2 * w + w / 2);
        while (q.Count > 0)
        {
            int i = q.Dequeue(), x = i % w, y = i / w;
            if (x > 0) push(i - 1);
            if (x < w - 1) push(i + 1);
            if (y > 0) push(i - w);
            if (y < h - 1) push(i + w);
        }
        // a white background leaves a pale fringe, so eat two pixels into the art
        for (int pass = 0; white && pass < 2; pass++)
        {
            var grow = (bool[])bg.Clone();
            for (int y = 1; y < h - 1; y++)
                for (int x = 1; x < w - 1; x++)
                {
                    int i = y * w + x;
                    if (bg[i - 1] || bg[i + 1] || bg[i - w] || bg[i + w]) grow[i] = true;
                }
            bg = grow;
        }
        // keying a noisy black leaves specks around the art, so only the biggest piece stays
        var piece = new int[w * h];
        int best = 0, bestSize = 0, pieces = 0;
        for (int s = 0; s < w * h; s++)
        {
            if (bg[s] || piece[s] != 0) continue;
            int size = 0;
            piece[s] = ++pieces; q.Enqueue(s);
            while (q.Count > 0)
            {
                int i = q.Dequeue(), x = i % w, y = i / w;
                size++;
                int[] nb = { x > 0 ? i - 1 : -1, x < w - 1 ? i + 1 : -1, y > 0 ? i - w : -1, y < h - 1 ? i + w : -1 };
                foreach (int j in nb) if (j >= 0 && !bg[j] && piece[j] == 0) { piece[j] = pieces; q.Enqueue(j); }
            }
            if (size > bestSize) { bestSize = size; best = pieces; }
        }
        for (int i = 0; i < w * h; i++) if (piece[i] != best) bg[i] = true;
        int l = w, t = h, r = 0, b = 0;
        for (int i = 0; i < w * h; i++)
        {
            if (bg[i]) { p[i * 4 + 3] = 0; continue; }
            int x = i % w, y = i / w;
            l = Math.Min(l, x); r = Math.Max(r, x); t = Math.Min(t, y); b = Math.Max(b, y);
        }
        if (!crop) { l = 0; t = 0; r = w - 1; b = h - 1; }
        using (var full = new Bitmap(w, h, PixelFormat.Format32bppArgb))
        {
            var o = full.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.WriteOnly, PixelFormat.Format32bppArgb);
            Marshal.Copy(p, 0, o.Scan0, p.Length);
            full.UnlockBits(o);
            return full.Clone(new Rectangle(l, t, r - l + 1, b - t + 1), PixelFormat.Format32bppPArgb);
        }
    }
}
'@
$root = Join-Path $PSScriptRoot 'ui_png'
$hud = Join-Path $root 'Hud'
$slices = Join-Path $root 'Slices'
New-Item -ItemType Directory -Force $hud, $slices | Out-Null

function Save-Resized($Source, $Target, $Width, $Height, $DrawW, $DrawH) {
    $bmp = New-Object System.Drawing.Bitmap $Width, $Height, ([System.Drawing.Imaging.PixelFormat]::Format32bppPArgb)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.InterpolationMode = 'HighQualityBicubic'; $g.PixelOffsetMode = 'HighQuality'
    $wrap = New-Object System.Drawing.Imaging.ImageAttributes
    $wrap.SetWrapMode('TileFlipXY')
    $x = [int](($Width - $DrawW) / 2); $y = [int](($Height - $DrawH) / 2)
    $g.DrawImage($Source, (New-Object System.Drawing.Rectangle $x, $y, $DrawW, $DrawH), 0, 0, $Source.Width, $Source.Height, 'Pixel', $wrap)
    $bmp.Save($Target, [System.Drawing.Imaging.ImageFormat]::Png)
    $g.Dispose(); $bmp.Dispose()
}

# sigils: centred on a square canvas so every order lines up
$size = 192
foreach ($order in 'Cleave', 'Feast', 'Quake', 'Carapace') {
    foreach ($variant in '', '_White') {
        $name = "T_Lore_Sigil_$order$variant"
        $src = [System.Drawing.Image]::FromFile((Join-Path $root "$name.png"))
        $scale = $size / [Math]::Max($src.Width, $src.Height)
        Save-Resized $src (Join-Path $hud "${name}_Hud.png") $size $size ([int][Math]::Round($src.Width * $scale)) ([int][Math]::Round($src.Height * $scale))
        $src.Dispose()
    }
}

# Gemini HUD art: name | background to key (black, white, ring = black including the middle, none)
# | how it is saved (width = at this width, twice the on-screen size; slice = 9-slice frame at on-screen height)
$items = @'
T_HUD_Bar_Frame|black|width|920
T_HUD_Bar_Fill_Health|none|width|920
T_HUD_Bar_Fill_Health_Critical|none|width|920
T_HUD_Boss_Frame|white|width|1520
T_HUD_Boss_Frame_Enraged|white|width|1520
T_HUD_Boss_Bar_Fill|none|width|1520
T_HUD_Pip_Empty|black|width|48
T_HUD_Pip_Full|black|width|48
T_HUD_Devour_Ring_Track|ring|full|256
T_HUD_Devour_Ring_Fill|ring|full|256
T_HUD_Panel|black|slice|200
T_HUD_AbilityCard_Normal|black|slice|128
T_HUD_AbilityCard_Equipped|black|slice|128
T_HUD_AbilityCard_Locked|black|slice|128
T_HUD_FormCard_Inactive|black|slice|76
T_HUD_FormCard_Active|black|slice|76
'@ -split "`n"
$made = 0
foreach ($line in $items) {
    $name, $key, $mode, $value = $line.Trim() -split '\|'
    $file = Get-ChildItem -Path $HudSource -File -ErrorAction SilentlyContinue | Where-Object BaseName -eq $name | Select-Object -First 1
    if (-not $file) { "skipped $name, not in $HudSource"; continue }
    if ($key -eq 'none') { $art = [System.Drawing.Image]::FromFile($file.FullName) }
    else { $art = [HudKey]::Key($file.FullName, ($key -eq 'white'), ($key -eq 'ring'), ($mode -ne 'full')) }
    if ($mode -eq 'slice') { $h = [int]$value; $w = [int][Math]::Round($art.Width * $h / $art.Height); $target = Join-Path $slices "${name}_9s.png" }
    else { $w = [int]$value; $h = [int][Math]::Round($art.Height * $w / $art.Width); $target = Join-Path $hud "$name.png" }
    Save-Resized $art $target $w $h $w $h
    "{0,-34} {1}x{2}  (from {3}x{4})" -f $name, $w, $h, $art.Width, $art.Height
    $art.Dispose(); $made++
}
# form icons, centred on a square canvas
foreach ($form in 'Executioner', 'Beast', 'Mauler', 'Bulwark') {
    $name = "T_Icon_$form"
    $file = Get-ChildItem -Path $HudSource -File -ErrorAction SilentlyContinue | Where-Object BaseName -eq $name | Select-Object -First 1
    if (-not $file) { "skipped $name, not in $HudSource"; continue }
    $art = [HudKey]::Mono($file.FullName)
    $scale = $size / [Math]::Max($art.Width, $art.Height)
    Save-Resized $art (Join-Path $hud "$name.png") $size $size ([int][Math]::Round($art.Width * $scale)) ([int][Math]::Round($art.Height * $scale))
    "{0,-34} from {1}" -f $name, $file.Name
    $art.Dispose()
}
"wrote the lore sigils, form icons and $made HUD images into $root"
