/*
 * vblank.h  The panel's refresh (Pandory DX)
 *
 * SDL's driver on the device puts a picture up without waiting for the refresh, and the panel is 59.52 Hz, not the arcade's
 * 59.6 Hz: a game paced by a timer drifts through the refresh and a picture is shown twice or lost about every 12 seconds, whatever its
 * fps log says. The kernel can be asked directly (DRM_IOCTL_WAIT_VBLANK); that needs no DRM master, so it works beside SDL.
 */
#ifndef VBLANK_H
#define VBLANK_H

/* Opens /dev/dri/card0 and measures the refresh period; 1 = usable (period in ms), 0 = the caller's timer paces. */
int vb_open(double* period_ms);
/* the refresh count now, without waiting */
unsigned vb_count(void);
/* waits until the count reaches `seq` (at once when it already has) and returns the count; 0xFFFFFFFF = the wait failed (stop using it) */
unsigned vb_wait_until(unsigned seq);
void vb_close(void);

#endif
