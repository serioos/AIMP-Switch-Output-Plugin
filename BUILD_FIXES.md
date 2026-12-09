# Build fix: typed COM out-parameters

The previous GitHub Actions compiler log showed invalid conversions from `void**`
to interface-specific pointer types. The C++ COM smart pointer already provides
`T** put()`, so those calls now use the typed form.

Fixed calls in `src/OutputSwitcher.cpp`:

- `IAIMPConfig::GetValueAsString` → `IAIMPString**`
- `IMMDeviceEnumerator::EnumAudioEndpoints` → `IMMDeviceCollection**`
- `IMMDeviceCollection::Item` → `IMMDevice**`
- `IMMDevice::OpenPropertyStore` → `IPropertyStore**`
- `IMMDeviceEnumerator::GetDefaultAudioEndpoint` → `IMMDevice**`

Calls such as `CoCreateInstance`, `QueryInterface`, and AIMP `CreateObject` /
`GetValueAsObject` continue using `put_void()` where their declarations expect
`void**`.

The repository source-safety test now checks the corrected typed call sites.
Run the GitHub Actions workflow again to perform the actual Windows x64
cross-compilation. This local environment does not have the MinGW-w64 compiler
or network access to fetch the AIMP SDK, so a full compile could not be run here.
