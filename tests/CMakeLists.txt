# Each test is a small program that returns 0 if everything is fine
foreach(name test_filters test_receivers test_app_receiver)
    add_executable(${name} ${name}.cpp signals.h)
    target_link_libraries(${name} gqrx-engine)
    set_target_properties(${name} PROPERTIES AUTOMOC OFF)
    add_test(NAME ${name} COMMAND ${name})
endforeach()

# Not a test: measures how fast each mode is
add_executable(benchmark benchmark.cpp signals.h)
target_link_libraries(benchmark gqrx-engine)
set_target_properties(benchmark PROPERTIES AUTOMOC OFF)
