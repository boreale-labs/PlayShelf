# Copies the shared agent `make agent` prepared (tools/carry_agent.py:
# exefs.nsp and its version.txt, which says which boreale-link it is) into the
# romfs, as sysmodules/agent/: what the kit's Components screen installs from
# (boreale-kit's util/sysmodule). An agent not prepared (the desktop and web
# builds, a checkout without devkitPro) is left out: the screen then says so.
#   cmake -DAGENT=<its folder> -DDEST=… -P bundle_sysmodules.cmake
# A Switch 2 build carries none: the agent is a sysmodule of the Switch's, built by `make agent` with libnx.
if (SKIP_AGENT)
    message(STATUS "romfs: no agent for a Switch 2")
    return()
endif ()
if (EXISTS "${AGENT}/exefs.nsp" AND EXISTS "${AGENT}/version.txt")
    file(COPY "${AGENT}/exefs.nsp" "${AGENT}/version.txt" DESTINATION "${DEST}/agent")
    message(STATUS "romfs: sysmodule agent")
endif ()
