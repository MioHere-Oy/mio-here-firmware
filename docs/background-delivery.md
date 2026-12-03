# Live Bluetooth delivery

Firmware 0.11.1 extends secured-owner maintenance operation 3 with receive mode
2. The six-byte command is `f0 4d 48 01 03 02`; the existing acknowledgement is
unchanged. Mode 0 stops reception. Mode 1 retains the existing two-second App
heartbeat and six-second expiry used by Android and foreground-only clients.

Mode 2 allows an idle, encrypted, bonded BLE connection to wait for a Core
Bluetooth event without requiring a suspended iOS timer to run. The first queued
frame starts a six-second deadline for the pending delivery batch. Additional
frames or repeated mode-2 commands do not extend that deadline. Once the queue
is drained, the connection returns to idle. Expiry ends the session; unread
frames are discarded, and a new App session clears the queue before receiving.
Disconnect and explicit stop also invalidate pending delivery. There is no
offline inbox, history recovery or reconnect catch-up.

The App negotiates mode 2 only on iOS with firmware 0.11.1 or newer and declares
the `bluetooth-central` background mode. It corrects device time from the phone
when processing a wake event; the radio RTC is not an independent time source.
Older firmware retains foreground-only behavior on iOS. Android's foreground
service and heartbeat remain unchanged.

Host tests cover idle sessions, first-delivery deadlines, repeated commands,
draining, stop, invalid modes, timer rollover and the original heartbeat mode.
Compilation and simulator tests do not prove physical iPhone background BLE
delivery. Lock-screen reception, system suspension, force-quit, Bluetooth loss
and local notifications require an actual iPhone before an acceptance claim.
Force-quit or an unavailable BLE link cannot be treated as reliable reception.
