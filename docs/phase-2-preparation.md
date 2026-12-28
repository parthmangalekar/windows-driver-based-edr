# Phase 2.4 — Host preparation for a disposable test guest

This procedure ends with a private local bundle. Keep the original build
outputs, signing key, certificate, symbols and manifest outside patch captures.
Use x64 Developer PowerShell from the repository root with the
[selected tools](../README.md#development-environment). Stop on any unexpected
error. Check each native exit code before continuing.

## Rebuild in a fresh directory

Choose a fresh local directory outside Git and synchronized folders. Record
the hashes of existing Debug and Release images and PDBs before rebuilding.

```powershell
$ErrorActionPreference = 'Stop'
$id = Get-Date -Format yyyyMMdd-HHmmss
$root = Join-Path $HOME "EDR-Lab-Artifacts\$id"
$build = "$root\unsigned"
$out = "$root\deployment"
New-Item -ItemType Directory -Path $root,$out | Out-Null
$sym = "${env:ProgramFiles(x86)}\Windows Kits\10\Debuggers\x64\symchk.exe"
MSBuild.exe driver\Edr.vcxproj /t:Rebuild /p:Configuration=Debug /p:Platform=x64 /p:SignMode=Off "/p:OutDir=$build\" "/p:IntDir=$root\obj\"
if ($LASTEXITCODE) { throw 'Build failed' }
python -m unittest discover -s tests -v
if ($LASTEXITCODE) { throw 'Synthetic tests failed' }
& $sym /v "$build\Edr.sys" /s $build
if ($LASTEXITCODE) { throw 'Check symbols' }
dumpbin.exe /headers /imports "$build\Edr.sys"
Get-AuthenticodeSignature "$build\Edr.sys"
```

Require unsigned native x64, Check integrity, KMDF binding, notification
and precise clock imports. Match the PE CodeView RSDS GUID and age to
SymChk's PdbSignature and PdbDbiAge. Confirm the local private PDB path.

## Sign a copy

Create a dedicated identity once per approved signing period. For later
builds select that exact certificate by thumbprint in CurrentUser\My and
check validity and key policy again. Never export the key or grant host trust.

```powershell
$cert = New-SelfSignedCertificate -Type CodeSigningCert -Subject "CN=EDR Lab Debug $id" -CertStoreLocation Cert:\CurrentUser\My -Provider 'Microsoft Software Key Storage Provider' -KeyAlgorithm RSA -KeyLength 3072 -KeyExportPolicy NonExportable -HashAlgorithm SHA256 -NotAfter (Get-Date).AddMonths(6)
$key = [System.Security.Cryptography.X509Certificates.RSACertificateExtensions]::GetRSAPrivateKey($cert)
try {
    if ([int]$key.Key.ExportPolicy -ne 0) { throw 'Unexpected export policy' }
} finally { $key.Dispose() }
Export-Certificate -Cert $cert -FilePath "$out\EdrLab.cer" -Type CERT -NoClobber
Copy-Item -LiteralPath "$build\Edr.sys","$build\Edr.pdb" -Destination $out
signtool.exe sign /v /s My /sha1 $cert.Thumbprint /fd SHA256 "$out\Edr.sys"
if ($LASTEXITCODE) { throw 'Signing failed' }
& $sym /v "$out\Edr.sys" /s $out
if ($LASTEXITCODE) { throw 'Signed image symbol check failed' }
dumpbin.exe /headers "$out\Edr.sys"
signtool.exe verify /pa /v "$out\Edr.sys"
signtool.exe verify /kp /v "$out\Edr.sys"
```

The /sha1 argument selects the certificate. The file digest uses SHA-256.
This local signature has no timestamp. Recheck validity before use.
Require unchanged RSDS identity, identical PDB bytes, Check integrity and
the expected signer. Confirm the exported CER has no private key.

## Separate signature integrity from trust

Record both [SignTool](https://learn.microsoft.com/windows-hardware/drivers/devtest/signtool)
results. With a self-signed certificate absent from trusted roots, expect
an untrusted chain under both policies. This remains a failed trust check.
Investigate any other error. Never change host trust to make verification pass.

For the single embedded signature produced here, decode the PE certificate
table's WIN_CERTIFICATE payload with .NET SignedCms. Use CheckSignature(true)
to verify the signature independently of chain trust. Match the signer to
the exported CER. Compare the SHA-256 digest in the signed indirect data to
the Authenticode image digest reported by SignTool. For this contiguous
PE32+ image with a final certificate table, independently hash the bytes
before the table excluding the four-byte checksum and eight-byte security
directory entry. The whole-file hash below includes the signature.

```powershell
'Edr.sys','Edr.pdb','EdrLab.cer' | ForEach-Object {
    "$((Get-FileHash "$out\$_" -Algorithm SHA256).Hash)  $_"
} | Set-Content "$out\SHA256SUMS.txt" -Encoding ascii
Get-FileHash "$out\SHA256SUMS.txt" -Algorithm SHA256
```

Record the manifest hash independently and recheck all entries. Confirm
the original outputs are unchanged. Keep symbols on the host for WinDbg.
Stop before transfer. Follow the [runtime gates](phase-2-runtime.md) only
under separate authorization. Guest acceptance of
[test-signed code](https://learn.microsoft.com/windows-hardware/drivers/install/the-testsigning-boot-configuration-option)
requires its own policy review even with a working debugger.
