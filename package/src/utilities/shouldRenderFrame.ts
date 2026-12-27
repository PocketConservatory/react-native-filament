// Frames of a display arrive a little early or late. Without this tolerance a frame that is due but arrived a
// fraction of a millisecond early would be skipped, e.g. a 60 Hz display limited to 30 FPS would render 20 FPS.
const FRAME_TIME_TOLERANCE_NS = 2e6

/**
 * Whether a frame should be rendered when a view is limited to `maxFrameRate` frames per second.
 *
 * @param timestamp The timestamp of the frame in nanoseconds.
 * @param lastRenderedTimestamp The timestamp of the last frame that was rendered, in nanoseconds.
 * @param maxFrameRate The maximum number of frames to render per second.
 */
export function shouldRenderFrame(timestamp: number, lastRenderedTimestamp: number, maxFrameRate: number): boolean {
  'worklet'
  return timestamp - lastRenderedTimestamp >= 1e9 / maxFrameRate - FRAME_TIME_TOLERANCE_NS
}
