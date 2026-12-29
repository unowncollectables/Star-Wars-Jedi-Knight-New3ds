# make-gate-pk3.ps1 - builds a small pk3 holding what Jedi Academy needs
# for a few levels (default yavin1 and yavin1b), copied out of YOUR OWN
# pk3s, and cuts it into 9 MB parts that fit the Google Drive connector,
# so the 3DS port can be tested in an emulator in the cloud.
#
# It only reads your pk3s. It writes jka-gate.pk3 and jka-gate.pk3.001,
# .002, ... in the folder you run it from. Nothing is sent anywhere; you
# upload the parts yourself.
#
# Which files:
#  - With a files-used.txt (written by port builds M5B55+ on the SD card,
#    sdmc:/jka/files-used.txt) next to this script: exactly those files.
#  - Without one: worked out from the levels' own .bsp files. Every
#    texture and map-object folder the levels' surfaces, shaders and
#    entities use; the characters they spawn; all player species (for
#    character creation); weapons, items, effects, 2D art, fonts, menus,
#    text, scripts and shared data. Sound, music and video are left out
#    unless -WithSound (then sound effects and the levels' music, still
#    no voice lines or video).
#
# Also: every small text/data file (.txt .cfg .skin .npc .menu .ibi ...)
# anywhere, since the game reads some of them at every level start.
#  -AllCharacters  every models/players folder (cutscene and menu models).
#  -Skip x.pk3     leave out files already in x.pk3 (an earlier run), so a
#                  second run makes only the extras; both packs load.
#
# Use (PowerShell, in the folder holding this script):
#   powershell -ExecutionPolicy Bypass -File make-gate-pk3.ps1 -Base "D:\path\to\GameData\base"
# Extras on top of an earlier jka-gate run:
#   powershell -ExecutionPolicy Bypass -File make-gate-pk3.ps1 -Base "D:\path\to\GameData\base" -Out jka-gate2 -Skip jka-gate.pk3 -WithSound -AllCharacters
param(
    [Parameter(Mandatory=$true)][string]$Base,
    [string[]]$Maps = @("yavin1", "yavin1b"),
    [string]$List = "files-used.txt",
    [string]$Out = "jka-gate",
    [int]$PartBytes = 9000000,
    [switch]$WithSound,
    [switch]$AllCharacters,
    [string]$Skip = ""
)
$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
$here = (Get-Location).Path

function Norm([string]$p) { return $p.Replace('\', '/').ToLowerInvariant().Trim() }
function ReadEntryBytes($e) {
    $s = $e.Open(); $ms = New-Object System.IO.MemoryStream
    try { $s.CopyTo($ms) } finally { $s.Dispose() }
    return $ms.ToArray()
}
function ReadEntryText($e) { return [System.Text.Encoding]::ASCII.GetString((ReadEntryBytes $e)) }

# ---- open the pk3s; later names win (assets3 over assets0), as in the game
$paks = Get-ChildItem -LiteralPath $Base -Filter "*.pk3" | Where-Object { $_.Name -match '\.pk3$' -and -not $_.Name.ToLowerInvariant().StartsWith("jka-gate") } | Sort-Object Name   # never read our own output
if (-not $paks) { throw "No .pk3 files in $Base" }
$zips = @(); $index = @{}   # path -> entry (last pk3 wins)
foreach ($p in $paks) {
    $z = [System.IO.Compression.ZipFile]::OpenRead($p.FullName)
    $zips += $z
    foreach ($e in $z.Entries) {
        if ($e.FullName.EndsWith("/")) { continue }
        $index[(Norm $e.FullName)] = $e
    }
}
Write-Host ("pk3 files: {0}, entries: {1}" -f $paks.Count, $index.Count)

$want = @{}
$listPath = Join-Path $here $List
try {
if (Test-Path -LiteralPath $listPath) {
    # ---------------- exact list from a run on the console
    foreach ($line in Get-Content -LiteralPath $listPath) {
        $parts = $line.Split("`t")
        $path = Norm $parts[$parts.Count - 1]
        if ($path -and $index.ContainsKey($path)) { $want[$path] = $true }
    }
    Write-Host ("Using {0}: {1} files" -f $List, $want.Count)
} else {
    # ---------------- worked out from the levels' .bsp files
    $areas = @{}      # "textures/<x>" or "models/map_objects/<x>" folders to take whole
    $names = @{}      # shader / model / path names the levels mention
    $npcTypes = @{}
    $musicFiles = @{}
    function AddArea([string]$path) {
        $q = $path.Split('/')
        if ($q.Count -ge 3 -and $q[0] -eq "textures") { $areas["textures/" + $q[1]] = $true }
        if ($q.Count -ge 4 -and $q[0] -eq "models" -and $q[1] -eq "map_objects") { $areas["models/map_objects/" + $q[2]] = $true }
    }
    foreach ($m in $Maps) {
        $bspKey = "maps/" + $m.ToLowerInvariant() + ".bsp"
        if (-not $index.ContainsKey($bspKey)) { throw "Map not found in the pk3s: $bspKey" }
        $want[$bspKey] = $true
        foreach ($k in @($index.Keys)) {   # the level's own extras (.ent, .roff, .navdata, .vis ...)
            if ($k.StartsWith("maps/" + $m.ToLowerInvariant() + ".") -or $k.StartsWith("maps/" + $m.ToLowerInvariant() + "/")) { $want[$k] = $true }
        }
        $b = ReadEntryBytes $index[$bspKey]
        $ident = [System.Text.Encoding]::ASCII.GetString($b, 0, 4)
        if ($ident -ne "RBSP" -and $ident -ne "IBSP") { throw "$bspKey is not a BSP ($ident)" }
        # lump 0 = entities (text), lump 1 = shaders (64-byte name + 2 ints)
        $entOfs = [BitConverter]::ToInt32($b, 8);  $entLen = [BitConverter]::ToInt32($b, 12)
        $shOfs  = [BitConverter]::ToInt32($b, 16); $shLen  = [BitConverter]::ToInt32($b, 20)
        for ($o = $shOfs; $o + 72 -le $shOfs + $shLen; $o += 72) {
            $n = Norm ([System.Text.Encoding]::ASCII.GetString($b, $o, 64).Split([char]0)[0])
            if ($n) { $names[$n] = $true; AddArea $n }
        }
        $ents = [System.Text.Encoding]::ASCII.GetString($b, $entOfs, $entLen)
        foreach ($mt in [regex]::Matches($ents, '"([^"]+)"\s+"([^"]*)"')) {
            $key = $mt.Groups[1].Value.ToLowerInvariant(); $val = Norm $mt.Groups[2].Value
            if ($key -eq "classname" -and $val.StartsWith("npc_")) { $npcTypes[$val.Substring(4)] = $true }
            if ($key -eq "npc_type") { $npcTypes[$val] = $true }
            if ($key -eq "music") { $musicFiles[$val] = $true }
            if ($val.Contains("/")) {
                $v = $val -replace '\.(md3|glm|ase|jpg|tga|png|wav|mp3)$', ''
                $names[$v] = $true; AddArea $val
                if ($index.ContainsKey($val)) { $want[$val] = $true }
            }
        }
    }
    # shaders: the blocks named by the levels add the images they use (and their folders)
    $shaderImages = @{}
    foreach ($k in @($index.Keys)) {
        if (-not ($k.StartsWith("shaders/") -and $k.EndsWith(".shader"))) { continue }
        $want[$k] = $true
        $text = ReadEntryText $index[$k]
        $text = [regex]::Replace($text, '//[^\n]*', '')
        $depth = 0; $cur = $null; $tok = [regex]::Matches($text, '\{|\}|[^\s\{\}]+')
        $prev = $null
        foreach ($t in $tok) {
            $v = $t.Value
            if ($v -eq "{") { if ($depth -eq 0) { $cur = Norm $prev; if (-not $shaderImages.ContainsKey($cur)) { $shaderImages[$cur] = New-Object System.Collections.ArrayList } }; $depth++ }
            elseif ($v -eq "}") { $depth--; if ($depth -lt 0) { $depth = 0 } }
            elseif ($depth -ge 1 -and $cur -and $v.Contains("/")) { [void]$shaderImages[$cur].Add((Norm $v)) }
            $prev = $v
        }
    }
    foreach ($n in @($names.Keys)) {
        if ($shaderImages.ContainsKey($n)) { foreach ($img in $shaderImages[$n]) { AddArea $img; $names[($img -replace '\.(jpg|tga|png)$', '')] = $true } }
    }
    # characters the levels spawn: ext_data/npcs/*.npc maps an NPC type to its model folder
    $npcModel = @{}
    foreach ($k in @($index.Keys)) {
        if (-not ($k.StartsWith("ext_data/npcs/") -and $k.EndsWith(".npc"))) { continue }
        $text = [regex]::Replace((ReadEntryText $index[$k]), '//[^\n]*', '')
        $tk = @([regex]::Matches($text, '\{|\}|"[^"]*"|[^\s\{\}"]+') | ForEach-Object { $_.Value })
        $depth = 0; $cur = $null; $prev = $null
        for ($ti = 0; $ti -lt $tk.Count; $ti++) {
            $v = $tk[$ti]
            if ($v -eq "{") { if ($depth -eq 0 -and $prev) { $cur = $prev.Trim('"').ToLowerInvariant() }; $depth++ }
            elseif ($v -eq "}") { $depth--; if ($depth -lt 0) { $depth = 0 } }
            elseif ($depth -eq 1 -and $cur -and $v -ieq "playerModel" -and $ti + 1 -lt $tk.Count) { $npcModel[$cur] = $tk[$ti + 1].Trim('"').ToLowerInvariant() }
            $prev = $v
        }
    }
    $playerDirs = @{ "_humanoid" = $true }
    foreach ($m in $Maps) { $playerDirs["_humanoid_" + $m.ToLowerInvariant()] = $true }   # per-level cutscene animations
    $playerDirs["player"] = $true   # default player model/skin the game asks for
    # characters that only the levels' cutscene scripts spawn: read the compiled scripts
    # (scripts/<map>/... and any script an entity names, following scripts they run)
    $playerFolders = @{}
    foreach ($k in @($index.Keys)) { $q = $k.Split('/'); if ($q.Count -ge 4 -and $q[0] -eq "models" -and $q[1] -eq "players") { $playerFolders[$q[2]] = $true } }
    $scriptQueue = New-Object System.Collections.Queue
    $scriptSeen = @{}
    foreach ($k in @($index.Keys)) {
        foreach ($m in $Maps) { if ($k.StartsWith("scripts/" + $m.ToLowerInvariant() + "/") -and $k.EndsWith(".ibi")) { $scriptQueue.Enqueue($k) } }
    }
    foreach ($n in @($names.Keys)) { $sk = "scripts/" + $n + ".ibi"; if ($index.ContainsKey($sk)) { $scriptQueue.Enqueue($sk) } }
    while ($scriptQueue.Count -gt 0) {
        $sk = $scriptQueue.Dequeue()
        if ($scriptSeen.ContainsKey($sk)) { continue }
        $scriptSeen[$sk] = $true
        $sb = ReadEntryBytes $index[$sk]
        $str = [System.Text.Encoding]::ASCII.GetString($sb)
        foreach ($mt in [regex]::Matches($str, '[A-Za-z0-9_/\.\-]{3,}')) {
            $v = Norm $mt.Value
            if ($npcModel.ContainsKey($v)) { $npcTypes[$v] = $true }
            elseif ($playerFolders.ContainsKey($v)) { $playerDirs[$v] = $true }
            if ($v.Contains("/")) {
                if ($WithSound -and $index.ContainsKey($v)) { $want[$v] = $true }
                $nx = "scripts/" + ($v -replace '\.ibi$', '') + ".ibi"
                if ($index.ContainsKey($nx) -and -not $scriptSeen.ContainsKey($nx)) { $scriptQueue.Enqueue($nx) }
                $names[($v -replace '\.(md3|glm|ase|jpg|tga|png|wav|mp3)$', '')] = $true; AddArea $v
            }
        }
    }
    foreach ($t in $npcTypes.Keys) { if ($npcModel.ContainsKey($t)) { $playerDirs[$npcModel[$t]] = $true } else { $playerDirs[$t] = $true } }
    # always-needed shared data
    $always = @("shaders/", "scripts/", "ext_data/", "ui/", "strings/", "fonts/", "gfx/", "effects/",
                "models/weapons/", "models/weapons2/", "models/items/", "models/chunks/", "models/ammo/",
                "models/map_objects/generic/", "models/map_objects/imp_mine/", "textures/system/", "textures/common/",
                "textures/sfx/", "textures/effects/", "menu/", "levelshots/", "mp/", "default.cfg", "jaconfig.cfg")
    foreach ($k in @($index.Keys)) {
        $take = $false
        foreach ($a in $always) { if ($k.StartsWith($a) -or $k -eq $a) { $take = $true; break } }
        if (-not $take) {
            $q = $k.Split('/')
            if ($q.Count -ge 2 -and $q[0] -eq "textures" -and $areas.ContainsKey("textures/" + $q[1])) { $take = $true }
            elseif ($q.Count -ge 3 -and $q[0] -eq "models" -and $q[1] -eq "map_objects" -and $areas.ContainsKey("models/map_objects/" + $q[2])) { $take = $true }
            elseif ($q.Count -ge 3 -and $q[0] -eq "models" -and $q[1] -eq "players" -and ($AllCharacters -or $q[2].StartsWith("jedi_") -or $playerDirs.ContainsKey($q[2]))) { $take = $true }
            elseif ($k -match '\.(txt|cfg|skin|npc|sab|dat|efx|menu|shader|ibi|veh|vwp|str|ent|roff)$') { $take = $true }
            elseif ($names.ContainsKey(($k -replace '\.(jpg|tga|png|md3|glm|skin)$', ''))) { $take = $true }
            elseif ($WithSound -and $q[0] -eq "sound" -and -not ($q.Count -ge 2 -and $q[1] -eq "chars")) { $take = $true }
            elseif ($WithSound -and $q[0] -eq "music" -and ($musicFiles.ContainsKey($k) -or $musicFiles.ContainsKey(($k -replace '\.mp3$', '')))) { $take = $true }
        }
        if ($take) { $want[$k] = $true }
    }
    Write-Host ("Worked out from {0}: {1} files ({2} texture/model folders, {3} character folders, {4} scripts read)" -f ($Maps -join ", "), $want.Count, $areas.Count, $playerDirs.Count, $scriptSeen.Count)
}

# ---- leave out what an earlier pack already holds
if ($Skip) {
    $skipPath = $Skip; if (-not [System.IO.Path]::IsPathRooted($skipPath)) { $skipPath = Join-Path $here $skipPath }
    if (-not (Test-Path -LiteralPath $skipPath)) { throw "Skip pack not found: $skipPath" }
    if ((Resolve-Path -LiteralPath $skipPath).Path -eq (Join-Path $here ($Out + ".pk3"))) { throw "-Skip names the pack this run would write; use another -Out" }
    $sz = [System.IO.Compression.ZipFile]::OpenRead($skipPath); $skipped = 0
    try { foreach ($e in $sz.Entries) { $n = Norm $e.FullName; if ($want.ContainsKey($n)) { $want.Remove($n); $skipped++ } } } finally { $sz.Dispose() }
    Write-Host ("Left out {0} files already in {1}" -f $skipped, $Skip)
}

# ---- write the small pk3
$outZip = Join-Path $here ($Out + ".pk3")
if (Test-Path -LiteralPath $outZip) { Remove-Item -LiteralPath $outZip }
$dst = [System.IO.Compression.ZipFile]::Open($outZip, [System.IO.Compression.ZipArchiveMode]::Create)
$copied = 0
try {
    foreach ($k in ($want.Keys | Sort-Object)) {
        if (-not $index.ContainsKey($k)) { continue }
        $e = $index[$k]
        $ne = $dst.CreateEntry($e.FullName, [System.IO.Compression.CompressionLevel]::Optimal)
        $in = $e.Open(); $o = $ne.Open()
        try { $in.CopyTo($o) } finally { $o.Dispose(); $in.Dispose() }
        $copied++
    }
} finally { $dst.Dispose() }
} finally { foreach ($z in $zips) { $z.Dispose() } }

# ---- cut into parts (old parts removed first; only names ending .NNN)
Get-ChildItem -LiteralPath $here | Where-Object { $_.Name -match ('^' + [regex]::Escape($Out) + '\.pk3\.\d{3}$') } | Remove-Item
$fs = [System.IO.File]::OpenRead($outZip)
$i = 1
try {
    $buf = New-Object byte[] $PartBytes
    while (($r = $fs.Read($buf, 0, $PartBytes)) -gt 0) {
        $name = "{0}.pk3.{1:D3}" -f $Out, $i
        $w = [System.IO.File]::Create((Join-Path $here $name))
        try { $w.Write($buf, 0, $r) } finally { $w.Dispose() }
        $i++
    }
} finally { $fs.Dispose() }
$size = (Get-Item -LiteralPath $outZip).Length
Write-Host ("Done: {0} files, {1:N0} MB, {2} parts ({3}.pk3.001 to {3}.pk3.{4:D3})." -f $copied, ($size / 1MB), ($i - 1), $Out, ($i - 1))
Write-Host "Upload the numbered parts to one Google Drive folder."
