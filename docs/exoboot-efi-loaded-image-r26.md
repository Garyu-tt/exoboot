# Loaded Image and Device Path R26
Serialize a 96-byte Loaded Image Protocol, UTF-16LE fallback file path
nodes and caller-assigned vendor hardware device nodes. Host fixture
publishes these through existing static GUID registry in reserved RAM.
No actual image lifecycle, LoadImage/StartImage/UnloadImage, full
device-path traversal, real CPU execution or physical console changes.
The caller owns all referenced guest memory and device identities.
