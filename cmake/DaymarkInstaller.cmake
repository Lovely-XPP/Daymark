# IFW packages a complete deployment. Keep the normal application build
# independent of the installer tooling, especially on developer machines.
set(DAYMARK_IFW_ROOT "" CACHE PATH "Qt Installer Framework root containing bin/binarycreator")
set(DAYMARK_IFW_APP_DIR "" CACHE PATH "Already deployed Daymark directory for package_ifw")
if(DAYMARK_IFW_APP_DIR)
    set(_daymark_payload "${DAYMARK_IFW_APP_DIR}")
elseif(WIN32)
    set(_daymark_payload "${PROJECT_SOURCE_DIR}/dist/Daymark-${PROJECT_VERSION}")
else()
    set(_daymark_payload "${PROJECT_BINARY_DIR}/install")
endif()

if(WIN32)
    find_program(_daymark_powershell NAMES pwsh powershell)
    if(_daymark_powershell)
        add_custom_target(package_ifw
            COMMAND "${_daymark_powershell}" -NoProfile -File "${PROJECT_SOURCE_DIR}/scripts/package-ifw.ps1"
                -AppDir "${_daymark_payload}" -IfwRoot "${DAYMARK_IFW_ROOT}"
            COMMENT "Creating Daymark ${PROJECT_VERSION} Windows offline installer"
            VERBATIM)
    endif()
else()
    add_custom_target(package_ifw
        COMMAND "${CMAKE_COMMAND}" "-DAPP_DIR=${_daymark_payload}" "-DIFW_ROOT=${DAYMARK_IFW_ROOT}"
            "-DVERSION=${PROJECT_VERSION}" "-DOUTPUT_DIR=${PROJECT_SOURCE_DIR}/dist"
            "-DWORK_DIR=${PROJECT_BINARY_DIR}/ifw" "-DARCH=${CMAKE_SYSTEM_PROCESSOR}"
            -P "${PROJECT_SOURCE_DIR}/packaging/ifw/create.cmake"
        COMMENT "Creating Daymark ${PROJECT_VERSION} offline installer"
        VERBATIM)
endif()
