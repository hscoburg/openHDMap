# Release Checklist

## Versioning

1. Update the version in `CMakeLists.txt` via `project(openHDMap VERSION x.y.z)`.
2. Add the release entry to `CHANGELOG.md`.
3. Verify the README still reflects the current release version and the current build and usage commands.

## Validation

1. Run `cmake -S . -B build`.
2. Run `cmake --build build -j$(nproc)`.
3. Run `ctest --test-dir build --output-on-failure`.
4. Run `./run_docker_virtual.sh --smoke-test`.
5. Optionally run `./run_docker_gui.sh --smoke-test` on a machine with Docker daemon access.

Note: the virtual Docker mode is a validation workflow, not the primary interactive usage mode.

## Packaging

1. Run `./package_release.sh`.
2. Verify that `dist/openHDMap-<version>/` contains:
   - `openHDMap`
   - `map.html`
   - `plugins/download/*.so` and `plugins/export/*.so`
   - `README.md`
   - `LICENSE`
   - `THIRD_PARTY_LICENSES.md`
   - `CHANGELOG.md`
   - `run.sh`
3. Verify that `dist/openHDMap-<version>-linux-x86_64.tar.gz` was created.

## Tagging

1. Ensure the working tree only contains intended release changes.
2. Create an annotated tag:
   ```bash
   git tag -a v<version> -m "openHDMap v<version>"
   ```
3. Push the branch and the tag:
   ```bash
   git push origin <branch>
   git push origin v<version>
   ```

## Publication

1. Create the release entry in the Git hosting platform.
2. Attach `dist/openHDMap-<version>-linux-x86_64.tar.gz` as a release asset.
3. Copy the relevant `CHANGELOG.md` section into the release notes.