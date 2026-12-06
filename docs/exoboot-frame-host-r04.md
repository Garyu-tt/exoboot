# Host frame receiver R04 (#11)
python3 tools/exoboot/frame_decode.py recording.exr output.ppm
Reads a local concatenated EXR v1 packet recording, reconstructs the last
complete frame from ordered rows, drops incomplete frames after sequence gaps,
checks dimensions/length and converts XRGB8888 or RGB565 to PPM.
Existing output files are never overwritten. Tests use actual C producer.
No USB transport, live display, encryption, control or capture. Memory is
bounded by 4096x4096 geometry and input is capped at 65536 packets.
