/* Rewooled: a thread-safe count of StreamPlayer loader threads still running (stream_player.cpp). It lives in its own
 * file because <atomic> brings in the system C headers, which clash with the game's own (sdk/crt.h). */
#include <atomic>

static std::atomic<int> s_running(0);

void StreamLoaders_Begin() { s_running++; }
void StreamLoaders_End() { s_running--; }
int StreamLoaders_Running() { return s_running.load(); }
