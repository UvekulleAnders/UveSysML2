<#
.SYNOPSIS
Installs a signed UveSysML2 MSIX package for the current Windows user.
.DESCRIPTION
Windows validates the package signature, publisher trust, architecture and
dependencies. Supply any required framework packages from the release alongside
the application package. This script does not install certificates or pin a
version. After installation, check About for the version, build and build date.
.NOTES
Reviewed for development package version 1.0.9.0; not restricted to that version.
.EXAMPLE
.\scripts\Install-UveSysML2.ps1 -PackagePath C:\Downloads\UveSysML2.msix
.EXAMPLE
.\scripts\Install-UveSysML2.ps1 -PackagePath C:\Downloads\UveSysML2.msixbundle -DependencyPath C:\Downloads\Dependencies\x64\Framework.msix
#>
[CmdletBinding(SupportsShouldProcess = $true)]
param(
    [Parameter(Mandatory = $true)]
    [ValidateNotNullOrEmpty()]
    [string] $PackagePath,

    [string[]] $DependencyPath = @()
)

$ErrorActionPreference = 'Stop'

function Resolve-PackageFile {
    param(
        [string] $Path,
        [string[]] $Extensions
    )

    $item = Get-Item -LiteralPath $Path -ErrorAction Stop
    if ($item.PSProvider.Name -ne 'FileSystem' -or $item.PSIsContainer -or
        $Extensions -notcontains $item.Extension.ToLowerInvariant()) {
        throw "Expected a package file ($($Extensions -join ', ')): $Path"
    }
    return $item.FullName
}

$package = Resolve-PackageFile -Path $PackagePath -Extensions @('.msix', '.appx', '.msixbundle', '.appxbundle')
$dependencies = @(
    foreach ($path in $DependencyPath) {
        Resolve-PackageFile -Path $path -Extensions @('.msix', '.appx')
    }
)

if (-not (Get-Command Add-AppxPackage -ErrorAction SilentlyContinue)) {
    throw 'Add-AppxPackage is unavailable. Run this script in Windows PowerShell on Windows.'
}

if ($PSCmdlet.ShouldProcess($package, 'Install signed package for the current user')) {
    $parameters = @{ Path = $package; ErrorAction = 'Stop' }
    if ($dependencies.Count -gt 0) {
        $parameters.DependencyPath = $dependencies
    }
    Add-AppxPackage @parameters
    Write-Host 'Package installation completed for the current user.'
}
