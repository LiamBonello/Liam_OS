# Liam OS updates
The installed desktop uses KDE Discover for normal Debian application and kernel
updates, and unattended-upgrades for Debian security fixes (no automatic reboot).
Liam-specific changes are shipped as the versioned `liam-desktop-support` package.
The live USB has **no persistence** and is not the supported update target.

## One-time archive setup (repository owner)
1. Create a dedicated OpenPGP signing key on a trusted computer and keep a protected
   offline backup. Use a signing-capable key dedicated to this archive, not a personal key.
2. Export ONLY the armored public certificate to `desktop/updates/archive-key.asc`.
   Inspect its fingerprint out of band and commit it on Production, bumping
   `desktop/support/version` (Debian versions must increase on every release).
3. In repository Settings > Pages, choose GitHub Actions. Restrict the
   `github-pages` environment to Production and require owner review where available.
4. Save the private signing key as an environment secret named
   `LIAM_APT_SIGNING_KEY` (ASCII-armored export). For CI use a dedicated signing
   subkey protected by GitHub environment approval; keep the primary secret key
   offline. If the exported signing subkey is passphrase-protected, set the separate
   environment secret `LIAM_APT_SIGNING_PASSPHRASE`. Never commit or send a private key in chat.
5. After the exact Production desktop candidate passes and the installed-system
   qualification is completed, manually run the signed archive publishing workflow
   and approve the deployment. Validate the public InRelease before installation.
6. Build a candidate with that public key embedded. Its APT source will be scoped
   to the committed certificate; other Debian packages remain sourced from Debian.
   Without the public certificate, the package intentionally configures no Liam
   archive and Discover still shows ordinary Debian updates. When the signed archive is published, run `sudo liam-enable-updates` once from the installed OS. This validates the signature and enables the source; subsequent updates appear in Discover.

## Releases
Bump `desktop/support/version` for every Liam package change. Review diffs and tests,
then publish only vetted Production revisions. The archive is signed with an expiry;
republish the same approved version before expiry if no new version is released.
Do not install packages from unsigned archives or turn off APT signature checking.
Updating kernel or proprietary graphics packages may require reboot and recovery
testing; an integration package update is not an OS distribution upgrade.
