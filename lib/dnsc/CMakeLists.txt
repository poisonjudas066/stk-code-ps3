add_library(dnsc STATIC dns.c)

set_target_properties(dnsc PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS OFF
)

# PSL1GHT system headers use the GNU asm keyword, which strict C99 rejects
if(USE_PS3)
    set_target_properties(dnsc PROPERTIES C_EXTENSIONS ON)
endif()
