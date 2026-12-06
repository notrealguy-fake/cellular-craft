# GitLab CI/CD Setup for Minecraft 26.3 Client

## Overview
This project uses GitLab CI/CD to automatically build and test the Minecraft 26.3 client on every push.

## Pipeline Stages
1. **build_windows_msvc** - Windows MSVC build (primary)
2. **build_linux_mingw** - Linux cross-compile to Windows (MinGW)
3. **build_linux_native** - Linux native build for unit tests
4. **test** - Unit tests on all platforms
5. **package_release** - Creates release artifacts on tags

## Runner Requirements

### Windows Runner (Required for MSVC builds)
```bash
# On Windows machine with Visual Studio 2022 Build Tools
gitlab-runner register \
  --url https://gitlab.com/ \
  --registration-token YOUR_TOKEN \
  --executor shell \
  --tag-list "windows,msvc" \
  --description "Windows MSVC Builder"
```

**Prerequisites on Windows Runner:**
- Visual Studio 2022 Build Tools with "Desktop development with C++" workload
- CMake 3.20+
- Git for Windows
- Python 3.x

### Linux Runner (for cross-compile and native tests)
```bash
# On Linux machine
gitlab-runner register \
  --url https://gitlab.com/ \
  --registration-token YOUR_TOKEN \
  --executor docker \
  --docker-image ubuntu:22.04 \
  --tag-list "linux,docker" \
  --description "Linux Docker Builder"
```

## Pipeline Triggers
- **Push to any branch**: Full build + test
- **Merge requests**: Build + test
- **Tags**: Build + test + create release artifacts
- **Manual (web)**: Full build + test + package

## Artifacts
- **Build artifacts**: Executables and DLLs (1 week retention)
- **Test results**: JUnit XML reports
- **Release packages**: ZIP archives (30 days retention, on tags/main)

## Required Variables (GitLab CI/CD Settings)
Go to **Settings > CI/CD > Variables** and add:

| Variable | Value | Protected | Masked |
|----------|-------|-----------|--------|
| `CMAKE_BUILD_TYPE` | `Debug` | No | No |
| `CMAKE_GENERATOR` | `Visual Studio 17 2022` | No | No |

## Badge
Add to README.md:
```markdown
![Build Status](https://gitlab.com/your-username/cellular-craft/badges/main/pipeline.svg)
```

## Local Testing Before Push
```bash
# Windows (MSVC)
cmake -B build -DCMAKE_BUILD_TYPE=Debug -G "Visual Studio 17 2022" -A x64
cmake --build build --config Debug --parallel 4
ctest --test-dir build --output-on-failure

# Linux (MinGW cross-compile)
cmake -B build -DCMAKE_BUILD_TYPE=Debug -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-toolchain.cmake
cmake --build build --parallel 4
```

## Troubleshooting

### Common Issues

| Issue | Solution |
|-------|----------|
| `cl.exe` not found | Ensure VS Build Tools with C++ workload installed |
| `cmake` not found | Install CMake 3.20+ and add to PATH |
| `ninja` not found | `apt-get install ninja-build` or `choco install ninja` |
| Linker errors | Check `target_link_libraries` in CMakeLists.txt |
| Test timeouts | Increase `timeout` in `.gitlab-ci.yml` |

### Debug Failed Build
```bash
# Check runner logs in GitLab UI
# Download build artifacts from failed job
# Run locally with same CMake flags
```