"""Synthetic two-colour data and presenter rows for offline tests only."""
import json
import collect_g12_capture as c

PPM = c.HEADER + b'\x00\x01\x02\x03\x04\x05' * (c.PIXELS // 6)
META = dict(schema='p1-hoag-virtual-capture-v1', view=[1280,720], flip_y=1, kind='resource', cause='flush',
            native_width=720, native_height=1280, rotation=0, resource_id=2,
            texture_id=9, cursor_resource_id=1, crop=[0, 0, 1280, 720], frame=5,
            resource_frame=3, producer=8, consumer=8, requested_after_frame=3,
            request_seen_monotonic=[170000, 42], confirmed_monotonic=[170001, 12],
            pixel_bytes=2764800, format='P6 RGB8 top-left',
            capture_source='composed-back-buffer', capture_uploaded_pixels=False,
            physical_panel_observed=False, performance_measurement=False,
            presentation_confirmed=True)
RUNNER = b'''native-presenter frame=1 producer=1 consumer=1 resource=0 cursor=0 readback=0 kind=clear cause=reset resource_frames=0 cursor_frames=0 clear_frames=1
native-presenter import resource=2 texture=9 size=1280x720 format=2 flags=1
native-presenter frame=2 producer=3 consumer=3 resource=2 cursor=0 readback=0 kind=resource cause=scanout resource_frames=1 cursor_frames=0 clear_frames=1
native-presenter frame=3 producer=4 consumer=4 resource=2 cursor=0 readback=0 kind=resource cause=flush resource_frames=2 cursor_frames=0 clear_frames=1
native-presenter import resource=1 texture=6 size=64x64 format=2 flags=1
native-presenter capture=requested after_frame=3
native-presenter frame=4 producer=7 consumer=7 resource=2 cursor=1 readback=0 kind=cursor cause=cursor resource_frames=2 cursor_frames=1 clear_frames=1
native-presenter frame=5 producer=8 consumer=8 resource=2 cursor=1 readback=1 kind=resource cause=flush resource_frames=3 cursor_frames=1 clear_frames=1
native-presenter capture=complete frame=5 resource=2 producer=8 consumer=8 files=frame.ppm,frame.json physical_panel_observed=false performance_measurement=false
'''

SERIAL = (f'G02_XORG_CLIENT_DISPATCHED nonce={c.NONCE} display=:0 vt=2 '
          f'authenticated_xdpyinfo=0 records={c.X11}/clients-01 frame_claimed=false\r\n').encode()


def fixture():
    return dict(meta_raw=json.dumps(META,separators=(',',':')).encode(), ppm=PPM,
                status=b'0\n', baseline_raw=b'4\n')
