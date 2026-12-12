# Full Offline Bundle Validation

## Why separate it from ordinary CI

A fast pull-request build should compile and test the application without downloading multi-gigabyte optional asset collections. A manual full-bundle workflow validates the distributable offline library separately.

## Required workflow stages

1. Resolve the selected source manifests and pinned revisions.
2. Download each archive with retry and bounded timeout.
3. Verify archive checksum when the publisher supplies one; otherwise record the computed SHA-256 without claiming publisher verification.
4. Inspect ZIP paths and reject traversal, absolute paths, symlinks where unsafe, and unexpected archive expansion.
5. Extract while preserving intended relative paths.
6. Generate catalog metadata and thumbnail provenance.
7. Run license and attribution checks.
8. Verify required MPFB2 runtime metadata and hm08 reference mesh.
9. Build the Windows x64 application.
10. Stage application binaries, runtime dependencies, licenses, catalog and assets.
11. Reopen the staged catalog and verify every referenced file exists.
12. Produce a portable ZIP and a machine-readable validation report.

## Required report fields

- workflow run and source revision;
- pack ID, publisher, source URL, license, archive size and SHA-256;
- download/extraction status;
- number of catalog entries by category and format;
- missing thumbnails and placeholder count;
- missing files and compatibility status;
- application build/test results;
- final artifact name, size and checksum.

## Failure policy

A required pack failure fails the full-bundle workflow. Optional pack failure is reported distinctly and must not be silently counted as success. Unknown license is not equivalent to an open license. Missing publisher checksum is not equivalent to a failed checksum.

## Release gate

Do not call the bundle complete until the workflow produces an artifact and the staged catalog validation passes. A successful normal Windows CI run alone does not prove that the complete offline asset library was downloaded or packaged.
