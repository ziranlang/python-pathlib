# Changelog

## Unreleased

- Windows path replacements and relative paths keep drive-like filenames intact. Replacement errors preserve Python argument types and quoting.
- `os.path.normcase` preserves byte paths, including results from `__fspath__`.
- Bound and unbound `is_reserved()` calls now issue the Python 3.13 deprecation warning.
- Filesystem predicates and metadata queries accept byte paths and path-like objects that return bytes.
- Path classes expose parsers, property descriptors and methods callable with an explicit path. WindowsPath constructors report unsupported hosts.
- PureWindowsPath exposes Windows path parsing and joining on every host. UnsupportedOperation supports exception notes and traceback assignment.
