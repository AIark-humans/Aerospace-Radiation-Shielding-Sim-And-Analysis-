cmake_minimum_required(VERSION 3.16)
project(AerospaceShieldingSim LANGUAGES CXX)

include(../simulation/shielding/BuildSweep.cmake)
add_shielding_study(sim Polyimide sweep)
