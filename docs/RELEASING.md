# Publishing a new version

Pushing code to GitHub does not change anything for people who installed the
companion. They get a new version only when you publish a release.

1. Raise the version in the first lines of `CMakeLists.txt`, for example from
   `0.9.0` to `0.9.1`. Merge that to `main`.
2. Give that commit a tag with the same number and push the tag:

   ```powershell
   git switch main
   git pull
   git tag v0.9.1
   git push origin v0.9.1
   ```

3. GitHub builds, tests and packages it (see the **Actions** tab) and prepares a
   *draft* release with the installer, a portable zip and checksums.
4. Open **Releases** on GitHub, download the installer from the draft and try it.
5. Edit the notes and press **Publish release**. Only now can others see it.

People install it over their old version; their settings stay. The companion's
**Check for updates** menu item opens the releases page.

To make the same files on your own computer, install
[Inno Setup 6](https://jrsoftware.org/isdl.php) and run `.\scripts\package.ps1`.
They appear in `build\dist`.

## Unsigned for now

The files are not signed, so Windows may show "Windows protected your PC", and
an antivirus program may be suspicious. Signing would reduce this. If an
antivirus program blocks a release, report it to its maker as a false positive
instead of telling people to switch their protection off.
