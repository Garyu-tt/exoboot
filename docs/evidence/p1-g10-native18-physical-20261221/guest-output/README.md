# What the stock X11 client records can prove

**The G09/G10 diagnostic cannot establish an xmessage exit status from its exported files.** The guest records that status in RAM. The retained client marker proves the authenticated screen query and dispatch of a supervisor. No result for a physical G10 run is evaluated here.

## Reproduce offline

Use the public Exoboot docs/evidence directory and the original G02 CPIO file with SHA-256 4b73e7e01cb10f5cb97404595df34eda785f2cd8ed673e85ed40cfae93b465b3.

~~~sh
export EVIDENCE G02_CPIO
python3 -B check_guest_output.py --evidence "$EVIDENCE" --cpio "$G02_CPIO" | cmp - result.json
python3 -B -m unittest -v test_guest_output
python3 -B -O -m unittest -v test_guest_output
~~~

The checker pins 19 public sources and extracts only selected Python definitions. It parses the image as data, rebuilds both RAM scripts and command hashes, and compares the complete clients and _message branches against the immutable original. No shell is executed. No operator credentials, device connection, real transcript, process inspection, boot or network service is required. The five tests exercise both published client validators with synthetic prefixes and regenerated 576-byte command echoes. Only the synthetic Xorg help stream uses a test-specific hash.

## Evidence boundary

The original p1/diag-g02/xorg.sh has SHA-256 a629e30b43e5956a70063c0ea9f8b7c9ae8ddbf281f1ec9aad47b6703f2c7916. Line numbers refer to that original. The G09 and G10 RAM scripts have the same suffix from line 188 through the end, SHA-256 96cd0156b15a7ee88d033f016187191caa3e1c6c28b57a23c84f4d613ae1f693.

| Original lines | Writer and destination | Limit |
| --- | --- | --- |
| 214–221 | The clients branch runs xdpyinfo, stores its own status in xdpyinfo.status, checks status zero and screen structure, then records ready. | The screen query precedes the application attempt. |
| 222–224 | The parent dispatches _message in the background, redirects its stdout and stderr into supervisor.stdout and supervisor.stderr, saves the dispatch PID and prints G02_XORG_CLIENT_DISPATCHED. | The parent has no wait result here. Process scheduling does not order the two branches beyond dispatch. |
| 226–245 | The child checks the run identity, starts the original xmessage and sends application output into xmessage.stdout and xmessage.stderr. | The PID and optional start record precede any wait result. |
| 246–248 | The child waits for the command, writes xmessage.exit, then prints G02_XMESSAGE_EXIT to the already redirected supervisor.stdout. | This is a guest RAM record. An apparent echo or exit string on a serial stream cannot authenticate it. |

In each physical evidence directory, verify_g09_client_interval.py or verify_g10_client_interval.py lines 21–37 validate the echo, manifest checks and dispatch response. The corresponding collect_*_capture.py checks xdpyinfo and the dispatch record. Its five published files contain capture metadata, image, intent, signal status and baseline. The observer log list in verify_*_prefix.py contains no guest client directory. The status payload in make_*.py reads Xorg state only. The phase matcher treats G02_XMESSAGE_EXIT as a refusal condition.

The published G09-CLIENT-2314.md and g09-closure.json agree on the terminal serial length of 90,949 bytes and digest b2ccc8266d754175284670489db3984401a2ebf633dd5777f54a980264b7ddbf. The closure reports authenticated xdpyinfo status 0 and client dispatch. It does not claim xmessage execution. Neither a later resource swap nor an application timeout parameter supplies a wait status.

## Minimal future diagnostic

Use a distinct opt-in run and reader schema with a new owner and nonce. Keep the existing Ubuntu root, G02 image, Xorg, xmessage and earlier artifacts intact. After preserving the client and capture evidence, use a separately guarded read-only status phase in that future diagnostic. Require a fresh prompt, a sealed command echo and a verified dispatch under the same boot, script, display, VT and transaction. Derive the client directory from the fixed run layout. Check regular files without following symlinks, exact identity in ready, matching supervisor records and a complete decimal wait result in xmessage.exit. Require the exact single corresponding nonce-bound G02_XMESSAGE_EXIT record in supervisor.stdout and stable rereads. Missing records mean pending or unavailable. A discrepancy fails the check.

Publish only a bounded, versioned response with the run nonce, observation ordinal, numeric wait status, and lengths and hashes of the status and supervisor records. If application output provenance is needed, add stable lengths and digests for xmessage.stdout and xmessage.stderr. Never emit their contents, credentials or application arguments. The reader must reject mixed observations, duplicate records, echoes and incomplete lines. Keep this later proof separate from the earlier immutable capture interval. A wait result alone cannot distinguish every pre-exec failure or establish visible pixels. A separate live executable identity check would be needed for proof of execution, and a separate marker check for visibility.
