#pragma once
#if defined(NOTE4_LOCAL_CLOCK) && defined(BOARD_ZECTRIX_NOTE4)
// Returns only when UP was held to request the original TRMNL mode.
bool note4_local_clock_start();
#endif
