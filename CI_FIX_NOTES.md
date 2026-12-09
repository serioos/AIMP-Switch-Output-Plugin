# CI workflow fix

This revision addresses the GitHub Actions failure shown in the build log:

```text
./source/build.sh: Permission denied
Process completed with exit code 126
```

The workflow now starts the script explicitly with Bash:

```bash
bash source/build.sh ...
```

This avoids relying on the executable permission bit (`chmod +x`) being preserved when source files are uploaded to GitHub from a Windows machine or extracted from a ZIP archive.

It also updates the JavaScript actions to Node.js 24-compatible releases:

- `actions/checkout@v7`
- `actions/upload-artifact@v7`

The original Node.js 20 message was a deprecation warning, not the cause of exit code 126. The permission error was the build-stopping failure.
