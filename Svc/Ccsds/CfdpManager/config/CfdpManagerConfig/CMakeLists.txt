####
# Svc/Ccsds/CfdpManager/config/CfdpManagerConfig/CMakeLists.txt:
#
# CfdpManager configuration that uses framework types, and so cannot live in default/config.
####
register_fprime_config(
    AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/CfdpManagerCfg.fpp"
    DEPENDS
        Fw_Types
)
