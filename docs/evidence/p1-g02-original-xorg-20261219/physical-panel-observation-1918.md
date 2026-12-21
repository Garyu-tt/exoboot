# G02 physical panel observation — 2026-12-19

The owner supplied a photograph in the active development chat at approximately 19:18 UTC. The yellow Switch Lite LCD displays the original guest Linux console. The visible text is consistent with the exact G02 serial records:

- [215.601256] [drm] number of cap sets: 2
- [215.682759] [drm] Initialized virtio_gpu 0.1.0 0 for virtio-mmio.1 on minor 0
- [217.666739] Console: switching to colour frame buffer device 160x45
- [219.301596] virtio-mmio virtio-mmio.1: [drm] fb0: virtio_gpudrmfb frame buffer device

The supplied photograph is 1152x1536 JPEG, SHA256 a5f7a08bf01ac16dc38bf6a0f4dff639e2f6e886505ce885413ef8130f0c0d68. Original photo remains in the conversation; it is not republished because it contains surroundings and reflections. This is visual evidence of the guest framebuffer on the physical LCD, not a pixel-exact captured-frame attestation.

Panel orientation defect: compared with the landscape physical enclosure the displayed text is sideways and reflected. A vertical flip of the original portrait photograph makes the text readable. Investigate the presenter coordinate transforms and physical scanout orientation with an asymmetric corner/axis marker and original raw capture. Do not change the Ubuntu distribution or interrupt the active G02 merely for orientation. Exact corrective transform is not yet established.

Fresh physical serial read, command 0207, at 19:19:13 UTC confirmed original G02 runner 19183/start tick 15725568, identical argv, boot ID unchanged. Actual guest prompt skrillex-stock-gpu# and P1GPU-DRIVER-PASS/P1GPU-END observed. Presenter frame 839 producer=839 consumer=839, resource 2, resource_frames=837, clear_frames=2, readback=0. Only recorded supervisor fd 8 and runner fd 0 held the input FIFO.

Readiness phase was dispatched once, command 0208, using the pinned sender, fresh observed serial bytes 54172, digest 1a125f3d9a13bdf8ab27e37a7785d472cecb3ef98710423459eba268502bf646, uptime 160769. Host writer status 0 and identity stable. Latest observation 19:19:55 UTC showed command echo and 2427188668 retired instructions; guest completion not established. No repeat dispatch. Next: verify actual G02_GUEST_READINESS_COMPLETE and fresh actual prompt before Xorg start.

G02 physical text/2D output now confirmed; Xorg, graphical client, KDE and guest accelerated 3D remain unconfirmed. No reboot, SD, IPL, slot A, stock guest image or runtime modifications in this step.
