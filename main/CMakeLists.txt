
file(GLOB_RECURSE srcs *.c)

idf_component_register(SRCS ${srcs}
                    INCLUDE_DIRS "include")

# SprinterESP: serialise the AT core's transparent-transmission buffer
# (at_transparent_tx_fix.c).  -u keeps the wrappers linked whatever the
# library order.
foreach(wrap at_transparent_transmit_preprocess at_transparent_transmit)
    target_link_libraries(${COMPONENT_LIB} INTERFACE
        "-Wl,--wrap=${wrap}" "-Wl,-u,__wrap_${wrap}")
endforeach()
