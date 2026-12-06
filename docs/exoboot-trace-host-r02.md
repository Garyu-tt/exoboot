# Trace host decoder R02 (#13)
Run: python3 tools/exoboot/trace_decode.py trace.bin

Decodes the actual C EXTR v1 producer format, rejects invalid header, size,
stage and sequence. Interoperability tests generate a wrapped C ring and
decode it in Python. Timestamp units remain producer-defined; do not infer
elapsed time without a platform clock contract. No checksum/authentication
or persistent RAM integration yet. The local file reader is size-bounded.
