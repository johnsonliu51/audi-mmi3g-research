# MFi accessory identity

Place your own legitimately obtained, authorized and matching MFi accessory certificate and private key in this folder on the **local SD card**, before installation. Do not upload credentials to GitHub or share them with other users.

Required filenames:

| File | Format |
| --- | --- |
| `identity.pk8` | Unencrypted DER PKCS#8 accessory private key |
| `certificate.p7b` | DER PKCS#7 SignedData containing the matching single X.509 accessory certificate |

The files must be compatible with the receiver's supported identity format and authorized for the intended accessory use. Renaming another certificate or key does not make it compatible.

Copy the files directly to the SD card's root-level `mfi/` folder, next to `R11.sh` and `provision-mfi.sh`:

```text
SD root/
  R11.sh
  provision-mfi.sh
  mfi/
    identity.pk8
    certificate.p7b
  joint-diag/
    run.sh
    ...
```

When the existing supported diagnostic entry executes the R11 update, it automatically calls the identity importer after a successful application update. The importer copies and verifies both files in the project's persistent identity directory, without overwriting a different existing identity. No manual command is needed at that stage. Check the update log for `mfi_import=success` or `mfi_import=already_present`. An empty folder, missing file or invalid import will cause the credential step to fail.

When the receiver subsequently starts, it loads the local identity for the accessory authentication exchange. The iPhone must still accept the identity and complete the required authentication and pairing steps. Successful file import alone does not prove MFi authentication or a working CarPlay session.

Keep your original credentials securely backed up. Do not leave or distribute a copy on a shared SD card; remove the credential files from your card after confirming provisioning and retaining a secure backup.

**Development status:** This workflow currently requires the existing project diagnostic entry, matching resident menu and complete verified clean1 payload. It is not a fresh-install package for a stock MMI, and full phone authentication remains unverified. See [installation status](../../../docs/install.md).

## Vehicle verification

**Implemented and successfully vehicle-tested on December 13, 2026.** The K0742 installer logged `mfi_import=success` and exit 0. A later receiver run logged `identity_source=provisioned` and `r11_local_identity=opened`. This establishes successful credential import and subsequent local loading. The consolidated public script still requires a vehicle regression test; cold-power-cycle durability and peer MFi authentication have not been verified. The next research priority is Lockdown pairing, which currently stops at `phone_pair_check` (56), rather than developing the import interface again. See [field results](../../../docs/field-results.md).

## 中文说明

将自己合法取得、获授权且相互匹配的 MFi 私钥 `identity.pk8` 和证书 `certificate.p7b` 复制到本地 SD 卡根目录的 `mfi/` 文件夹，不要上传到 GitHub。支持的现有诊断入口完成 R11 应用更新后，会自动导入并校验这两个文件，已有不同身份不会被覆盖。导入后接收器将在后续连接时使用该身份进行配件认证；最终认证仍取决于 iPhone 接受该身份及完成配对。2026 年 12 月 13 日，MFi 凭据导入接口已通过 K0742 实车测试，安装日志显示 `mfi_import=success`、退出码 0，后续接收器亦成功打开本地身份。该功能已实现并验证成功；公开整理版脚本仍需回归测试。下一步研究重点为 Lockdown 配对（当前阻塞于 `phone_pair_check`，退出码 56），之后再验证 iPhone 对端 MFi 认证。目前尚未验证原厂车机首次安装、断电后的持久性或完整 CarPlay 会话。
