param(
    [Parameter(Mandatory = $true)][string]$SourceRoot,
    [Parameter(Mandatory = $true)][string]$TargetRoot,
    [string]$RenderingMediaRoot,
    [string]$SandboxTestMedia
)
$ErrorActionPreference = 'Stop'

function Copy-MediaFolder([string]$Source, [string]$Destination, [switch]$Required) {
    if (-not (Test-Path -LiteralPath $Source -PathType Container)) {
        if ($Required) { throw "Required media directory is missing: $Source" }
        Write-Warning "Optional media directory is missing: $Source"
        return
    }
    New-Item -ItemType Directory -Path $Destination -Force | Out-Null
    Get-ChildItem -LiteralPath $Source -Force | ForEach-Object {
        Copy-Item -LiteralPath $_.FullName -Destination $Destination -Recurse -Force
    }
}

if (-not (Test-Path -LiteralPath $SourceRoot -PathType Container)) {
    throw "Ogre Samples/Media directory is missing: $SourceRoot"
}
if ($RenderingMediaRoot) {
    $hdrSource = Join-Path $RenderingMediaRoot 'HDR'
    if (-not (Test-Path -LiteralPath (Join-Path $hdrSource 'PLAGC_HDR.compositor') -PathType Leaf)) {
        throw "PLAGC HDR compositor is missing: $hdrSource/PLAGC_HDR.compositor"
    }
}

foreach ($relative in 'Hlms/Common', 'Hlms/Pbs', 'Hlms/Unlit') {
    Copy-MediaFolder (Join-Path $SourceRoot $relative) (Join-Path $TargetRoot $relative) -Required
}

$debugPack = Join-Path $SourceRoot 'packs/DebugPack'
if (Test-Path -LiteralPath (Join-Path $debugPack 'Cube_d.mesh') -PathType Leaf) {
    Copy-MediaFolder $debugPack (Join-Path $TargetRoot 'packs/DebugPack') -Required
} else {
    $archive = Join-Path $SourceRoot 'packs/DebugPack.zip'
    if (-not (Test-Path -LiteralPath $archive -PathType Leaf)) {
        throw "Ogre debug mesh pack is missing: $archive"
    }
    $packs = Join-Path $TargetRoot 'packs'
    New-Item -ItemType Directory -Path $packs -Force | Out-Null
    Expand-Archive -LiteralPath $archive -DestinationPath $packs -Force
}
$cubeMesh = Join-Path $TargetRoot 'packs/DebugPack/Cube_d.mesh'
if (-not (Test-Path -LiteralPath $cubeMesh -PathType Leaf)) {
    throw "Sandbox mesh is missing after staging: $cubeMesh"
}

foreach ($relative in 'materials/textures', '2.0/scripts/materials/Common',
    'Compute/Tools', 'Compute/Algorithms/IrradianceFields', 'VCT') {
    Copy-MediaFolder (Join-Path $SourceRoot $relative) (Join-Path $TargetRoot $relative)
}

if ($RenderingMediaRoot) {
    $renderingTarget = Join-Path (Split-Path -Parent $TargetRoot) 'rendering_media'
    Copy-MediaFolder $hdrSource (Join-Path $renderingTarget 'HDR') -Required
    if (-not $SandboxTestMedia) {
        $SandboxTestMedia = Join-Path $RenderingMediaRoot 'SandboxTests'
    }
    Copy-MediaFolder $SandboxTestMedia (Join-Path $renderingTarget 'SandboxTests')
}
Write-Host "Sandbox media staged beside the executable: $TargetRoot"
