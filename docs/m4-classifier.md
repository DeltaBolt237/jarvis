# M4: the Stage 2 classifier (only if M3 says it's needed)

**Decide with data, not preference.** After M3's day of wear, count the false
candidates per hour from the `[SNAP] minute=` log lines (or by replaying
recordings with `tools/replay --gate-only`). If the three-snap pattern plus the
motion veto already keep false *triggers* under 1 per 8 h, Stage 2 may not be worth it.

## Collect on the wrist (the most common way TinyML projects quietly fail is training on desk recordings)

1. Flash `m4_collect` with a FAT32 microSD in the Sense board.
2. Wear it in the band, in the position you'll wear it. Snap 50–100 times through the day,
   clap sometimes, live normally.
3. Every Stage-1 onset becomes `/m4/<ms>_<pass|rej>.wav` (1 s, centered on the onset).
   `pass` = would have been a candidate. Those are the files that matter most.

## Label: four classes (not two)

`snap`, `clap`, `other_noise`, `background_noise`. A two-class snap/not-snap model has
no way to learn that a clap is *specifically* the thing most likely to fool it.

Quick labeling: listen with any player, then move files into folders named after the class.

## Train (Edge Impulse free Developer plan, no billing)

1. Create a project, then upload the folders, labeled by folder (Edge Impulse CLI: `edge-impulse-uploader --category split --label snap snap/*.wav`).
2. Impulse: 1000 ms window, MFE (or MFCC) block, Classification block.
3. Quantize to **INT8**. Read the reported RAM and flash; it must fit with headroom.
4. Judge by the **confusion matrix on held-out data recorded on the wrist**. Look at the
   snap-versus-clap cell, not just overall accuracy.
5. Deploy as **Arduino library**, then unzip into `firmware/lib/`.

## Integrate

`snap::Detector::set_classifier(fn, ctx)` already exists. The adapter needs the
audio around each candidate: keep a 1 s ring buffer (as `m4_collect` does), and in
`fn` copy the window ending about 0.5 s after `c.t_ms` into the Edge Impulse
`signal_t`, run `run_classifier()`, and return `true` only if `snap` has the top
score **and** confidence ≥ 0.7. Below that, return "unknown", which means reject.

Report the **on-device** accuracy at the gate, not the Edge Impulse figure.
