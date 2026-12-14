# Layer Style

Each enabled recipe is a dictionary of scalar parameters. A temporary layer supplies
live previews, throttled by a 50 ms timer. Cancel restores the original record.
OK commits one undoable update. Persistent recipes use the shared local store.

Shadow and outer glow render under the fill. Overlay, gradient, inner shadow, inner
glow and stroke use source alpha and padded edges. Size and distance are measured
in document pixels. Gradient has two stops, midpoint, angle and scale. Blends inside
a layer operate on that layer's buffers. Compare translucent edges, zero fill and
cross-layer blending against intended artwork before claiming visual parity.
