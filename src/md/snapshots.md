# Snapshot updates

The worker must process each packet in order. Only the resulting view can combine updates.
Text, usage and tool activity can change one person without changing the order or the desks.
Starting work on an idle session changes both. Rebuild the directory for that transition and for
any batch with a structural change.

Keep the live view and its disconnected copy together. Readers can hold either across publications.
Give each publication a separate lifetime so an old weak reference cannot acquire a recycled view.
Reuse storage only after the last reader releases both views. Track the changed sessions since the
previous publication so the worker can update a spare copy without losing intervening changes.
If a reader still holds the spare, copy the current view. Never wait for a reader.
