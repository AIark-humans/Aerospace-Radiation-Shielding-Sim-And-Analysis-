#pragma once

struct SimulationConfig;

bool ApplyCommandLineArguments(SimulationConfig& config, int argc, char* argv[], const char* defaultStudy);
