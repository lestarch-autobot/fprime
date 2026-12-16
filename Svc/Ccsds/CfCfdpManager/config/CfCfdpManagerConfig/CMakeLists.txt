####
# Svc/Ccsds/CfCfdpManager/config/CfCfdpManagerConfig/CMakeLists.txt:
#
# CfCfdpManager configuration that uses framework and CFDP types, and so cannot live in default/config.
####
register_fprime_config(
    AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/CfCfdpManagerCfg.fpp"
    DEPENDS
        Fw_Types
        Svc_Ccsds_CfdpManager_Types
)
