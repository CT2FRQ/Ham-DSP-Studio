# Writes the build date and time into a small header, once per build.
# The header only changes when the minute changes, so unchanged builds stay fast.
string(TIMESTAMP NR_STAMP "%d/%m/%Y %H:%M")
file(WRITE "${OUT}.tmp" "#define NR_BUILD_STAMP \"${NR_STAMP}\"\n")
execute_process(COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${OUT}.tmp" "${OUT}")
