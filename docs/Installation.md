# Installing UveSysML2

The installer installs a locally supplied, signed MSIX or MSIX bundle for the
current Windows user. It does not build the application, download a release, or
install for all users.

## Requirements

- A Windows version and processor architecture supported by the release.
- A UveSysML2 release package signed by a publisher trusted on the target
  computer, plus any framework dependencies supplied with that release.
- Windows PowerShell and the Windows Appx deployment service. Sideloading must
  be allowed by the device's policy.

No signed release package is currently published. A debug executable or an
unsigned package is not a general-install release. Obtain a signed package from
the publisher; do not install an unverified certificate to bypass Windows trust
checks. The script does not verify that the supplied package is UveSysML2:
verify its source and publisher before installing it.

## Install or update

In Windows PowerShell, from a trusted copy of this repository:

```powershell
.\scripts\Install-UveSysML2.ps1 -PackagePath 'C:\Downloads\UveSysML2.msix'
```

If the release includes required dependencies, pass the packages for the target
architecture explicitly:

```powershell
.\scripts\Install-UveSysML2.ps1 -PackagePath 'C:\Downloads\UveSysML2.msixbundle' -DependencyPath @(
    'C:\Downloads\Dependencies\x64\Framework1.msix',
    'C:\Downloads\Dependencies\x64\Framework2.appx'
)
```

Use the actual filenames supplied with the release. Windows reports missing,
incompatible or untrusted dependencies. `-WhatIf` previews the action without
installing; it does not validate the package's signature or dependencies.
Windows handles updates when the new package has the same package identity and
an appropriate version. If the required frameworks are already installed, omit
`-DependencyPath` to avoid redeploying them while other apps are using them.
Close the application before updating. Open **About** to check the version,
build and build date. To uninstall,
use **Settings > Apps > Installed apps**.

PowerShell execution policy may prevent running downloaded scripts. Follow your
organization's policy and inspect the script before running it; this installer
does not change execution policy or certificate stores.

## Release maintenance

Maintain `Package.appxmanifest` as the version source. Its four components are
`major.minor.build.revision`: the About box shows `major.minor` and `build`.
Increment the build number for each development step; increment major or minor
as appropriate and keep the resulting package version monotonically increasing.
Keep revision at zero. Update the `UveBuildDate=YYYY-MM-DD` comment in the
manifest when advancing the build number. This is the manually maintained
development build date, not the timestamp of every local compilation. Builds
read the manifest; they do not change it.
Review and update the installation script and these instructions at each
development step as packaging or dependencies change.

Create a Release MSIX or bundle using Visual Studio's **Package and Publish**
workflow, for the architectures being distributed. Ensure the manifest publisher matches the
signing certificate. Sign and timestamp the release with an appropriate
production certificate trusted by recipients; do not commit private keys.
Include the framework dependency packages generated for each architecture and
document their exact filenames with the release. Verify installation, update,
launch and uninstall on a clean supported Windows machine before publishing.
Revisit this script and these instructions whenever packaging, identity,
dependencies or supported architectures change.

See Microsoft's [MSIX signing guidance](https://learn.microsoft.com/en-us/windows/msix/package/signing-package-overview)
and [Add-AppxPackage reference](https://learn.microsoft.com/en-us/powershell/module/appx/add-appxpackage).
