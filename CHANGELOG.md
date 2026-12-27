# Changelog

## Unreleased

- Filesystem predicates and metadata queries accept byte paths and path-like objects that return bytes.
- Path classes expose parsers, property descriptors and methods callable with an explicit path. WindowsPath constructors report unsupported hosts.
- PureWindowsPath exposes Windows path parsing and joining on every host. UnsupportedOperation supports exception notes and traceback assignment.
