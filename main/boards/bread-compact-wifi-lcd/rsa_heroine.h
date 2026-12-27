// rsa v47: switchable heroines (avatar sets in the assets partition)
#pragma once

// Set by the board when heroines are available; called from any task, the board
// schedules the actual switch into the main task.
inline void (*g_rsa_set_heroine)(int index) = nullptr;
inline int g_rsa_heroine = 0;        // current, 1-based; 0 = feature not present
inline int g_rsa_heroine_count = 0;  // how many sets were found in assets
inline const char* const kRsaHeroineNames[] = {"Сині хвостики", "Котячі вушка", "Аніме (ZerGint)", "Неонові очі (Otto)"};
