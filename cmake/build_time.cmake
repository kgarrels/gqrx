# Run at the start of every build: writes the local date and time and the
# build type, if there is one, to OUTPUT
string(TIMESTAMP BUILD_TIME "%Y-%m-%d %H:%M")
set(BUILD_INFO "${BUILD_TIME} ${BUILD_TYPE}")
string(STRIP "${BUILD_INFO}" BUILD_INFO)
file(WRITE "${OUTPUT}" "#define BUILD_INFO \"${BUILD_INFO}\"\n")
