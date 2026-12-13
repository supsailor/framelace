# Framelace RTX Lab 13 optimization plan

Base: Lab 12 (`9d05fb5d52a8da9ed886ecf2513f8efff226c56d`). This branch is experimental. Preserve the existing input path, upscaler, Enhanced quality, contour protection and automatic bitrate.

## Alpha 1 — avoid unnecessary work

- Pass the first live interpolation phase from the scheduler to the GPU dispatch loop. Keep the original phase indices and sample positions. Skip expired output planes while retaining the source history needed by the next pair.
- Prefer fresh source frames after missed deadlines. Preserve the one-pair queue limit and GPU surface lifetimes.
- Coalesce repeated dithering messages before formatting. Move disk writes and flushing off render and input threads using a bounded queue. Never log controller values.
- Test zero through three expired phases, 2x/4x changes, reconnect, shutdown and queue overflow.

## Alpha 2 — stabilize presentation

Carry a fractional 120 Hz schedule across source pairs. Bound phase corrections, prioritize the first usable frame after a discontinuity and avoid catch-up bursts. Keep the Lab 12 schedule available for rollback. Use completed GPU timings without waiting on the rendering thread.

## Beta — recover from interruptions

Reset invalid motion history after a gap. Test packet reordering offline with 0, 0.5 and 1 ms budgets. Keep zero by default unless waiting within existing deadline slack improves delivery without increasing latency.

## Acceptance targets

Compare against Lab 12 on the same console, route, scene and settings. For a stable 30 fps source at 4x, target at least 118 image updates/s and 25% fewer intervals of 12.5 ms or longer. Check full-session stalls separately. Reject changes if mean or p95 client latency increases by more than 0.5 ms, controls feel slower, or image quality drops. Client timing does not measure end-to-end controller response.
