# CfCfdpManager Attribution

This component runs the CFDP engine of the NASA Core Flight System (cFS) CFDP (CF) application behind an F Prime component.

## Vendored Source

The directory `cf/` holds unmodified files of the CF application:

- **Repository**: https://github.com/nasa/CF
- **Version**: tag `v7.0.2-rc2-oss`, commit `c94f2f3f15db237e117ce7a13c58b4b645b2be39`
- **License**: Apache License 2.0 (`cf/LICENSE`)
- **Copyright**: Copyright (c) 2019 United States Government as represented by the Administrator of the National Aeronautics and Space Administration
- **NASA Docket**: GSC-18,447-1

Each file keeps its NASA copyright notice and license header. `cf/SHA256SUMS` lists the files and their digests; `cf/.clang-format` and `cf/SHA256SUMS` are additions of this component.

## New F Prime Code

Everything outside `cf/` is new code for F Prime and holds no CF source: the component (`CfCfdpManager.*`, the FPP model), the cFE and OSAL shim (`Shim/`), the build files and the tests.
