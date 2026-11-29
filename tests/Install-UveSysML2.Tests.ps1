$installer = Join-Path (Split-Path $PSScriptRoot -Parent) 'scripts\Install-UveSysML2.ps1'

Describe 'Install-UveSysML2' {
    BeforeEach {
        $package = Join-Path $TestDrive 'UveSysML2.msix'
        $dependency = Join-Path $TestDrive 'framework.appx'
        Set-Content -LiteralPath $package -Value 'test'
        Set-Content -LiteralPath $dependency -Value 'test'
        Mock Add-AppxPackage {}
    }

    It 'records the current development package version for maintenance' {
        $manifest = Join-Path (Split-Path $PSScriptRoot -Parent) 'Package.appxmanifest'
        $version = (Select-Xml -LiteralPath $manifest -XPath "/*[local-name()='Package']/*[local-name()='Identity']/@Version").Node.Value
        $notes = Get-Content -LiteralPath $installer -Raw
        $notes | Should Match ("Reviewed for development package version " + [regex]::Escape($version) + ";")
    }

    It 'passes the selected package and dependencies to Windows' {
        & $installer -PackagePath $package -DependencyPath @($dependency)
        Assert-MockCalled Add-AppxPackage -Times 1 -Exactly -Scope It -ParameterFilter {
            $Path -eq $package -and $DependencyPath.Count -eq 1 -and $DependencyPath[0] -eq $dependency
        }
    }

    It 'installs without an explicit dependency list' {
        & $installer -PackagePath $package
        Assert-MockCalled Add-AppxPackage -Times 1 -Exactly -Scope It -ParameterFilter {
            $Path -eq $package -and -not $DependencyPath
        }
    }

    It 'does not deploy in WhatIf mode' {
        & $installer -PackagePath $package -WhatIf
        Assert-MockCalled Add-AppxPackage -Times 0 -Exactly -Scope It
    }

    It 'rejects missing and wrong-type files before deployment' {
        { & $installer -PackagePath (Join-Path $TestDrive 'missing.msix') } | Should Throw
        { & $installer -PackagePath $package -DependencyPath (Join-Path $TestDrive 'bad.txt') } | Should Throw
        Set-Content -LiteralPath (Join-Path $TestDrive 'bad.txt') -Value 'test'
        { & $installer -PackagePath (Join-Path $TestDrive 'bad.txt') } | Should Throw
        Assert-MockCalled Add-AppxPackage -Times 0 -Exactly -Scope It
    }

    It 'surfaces deployment failures' {
        Mock Add-AppxPackage { throw 'Deployment failed' }
        { & $installer -PackagePath $package } | Should Throw 'Deployment failed'
    }
}
