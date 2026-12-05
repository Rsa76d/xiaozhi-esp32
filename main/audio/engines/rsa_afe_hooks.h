// rsa: live controls for the running AFE (noise suppression, AGC, wake-word threshold).
// Return false when no AFE instance is running. Board code calls them from the web UI / HA.
#pragma once

bool RsaAfeSetNs(bool on);
bool RsaAfeSetAgc(bool on);
// pct 40..95 sets the WakeNet threshold, anything else restores the model default.
bool RsaAfeSetWakeThreshold(int pct);
