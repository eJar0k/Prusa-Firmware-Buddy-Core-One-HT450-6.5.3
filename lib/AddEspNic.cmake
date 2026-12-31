# The SDKs cannot be installed by bootstrap.py on Windows. Allow using prebuilt images instead, see
# utils/extract_esp_nic.py for getting them from an official release of the same version.
set(ESP_NIC_PREBUILT_DIR
    ""
    CACHE PATH "Directory with prebuilt Wi-Fi images, empty to build them from the sources"
    )
if(ESP_NIC_PREBUILT_DIR)
  set(images "${ESP_NIC_PREBUILT_DIR}/uart_wifi.bin" "${ESP_NIC_PREBUILT_DIR}/bootloader.bin"
             "${ESP_NIC_PREBUILT_DIR}/partition-table.bin"
      )
  foreach(image ${images})
    if(NOT EXISTS "${image}")
      message(FATAL_ERROR "Missing prebuilt Wi-Fi image ${image}, see utils/extract_esp_nic.py")
    endif()
  endforeach()
  message(STATUS "Using prebuilt Wi-Fi images from ${ESP_NIC_PREBUILT_DIR}")
  add_custom_target(esp-firmware DEPENDS ${images})
  set(ESP_NIC_IMAGES
      ${images}
      PARENT_SCOPE
      )
  return()
endif()

if(HAS_EMBEDDED_ESP32)
  set(variant esp32)
  get_dependency_directory("esp-idf" sdk_dir)
else()
  set(variant esp8266)
  get_dependency_directory("esp8266-rtos-sdk" sdk_dir)
endif()

get_filename_component(sdk_dir "${sdk_dir}" REALPATH)

set(project_dir "${CMAKE_CURRENT_SOURCE_DIR}/esp-nic")
# Build dir per SDK path (the SDK's build caches it), short hash to keep ESP-IDF paths short
string(MD5 sdk_tag "${sdk_dir}")
string(SUBSTRING "${sdk_tag}" 0 8 sdk_tag)
set(build_dir "${CMAKE_BINARY_DIR}/${variant}-nic-build-${sdk_tag}")
set(images "${build_dir}/uart_wifi.bin" "${build_dir}/bootloader/bootloader.bin"
           "${build_dir}/partition_table/partition-table.bin"
    )

file(GLOB_RECURSE sources CONFIGURE_DEPENDS "${project_dir}/main/*")
list(APPEND sources "${project_dir}/CMakeLists.txt" "${project_dir}/${variant}.sdkconfig"
     "${project_dir}/build.py"
     )
# dependency on SDK version is defined implicitly by sdk_dir variable in add_custom_command

file(STRINGS "${sdk_dir}/missing-components.txt" missing_components)

get_filename_component(cmake_bin_dir "${CMAKE_COMMAND}" DIRECTORY)
get_filename_component(ninja_bin_dir "${CMAKE_MAKE_PROGRAM}" DIRECTORY)
get_filename_component(python_bin_dir "${Python3_EXECUTABLE}" DIRECTORY)

# cmake-format: off
add_custom_command(
  OUTPUT ${images}
  COMMAND
    ${CMAKE_COMMAND} -E env "IDF_PATH=${sdk_dir}" "IDF_TOOLS_PATH=${sdk_dir}/.idf-tools"
    "EXCLUDE_COMPONENTS=${missing_components}"
    "PATH=${cmake_bin_dir}:${ninja_bin_dir}:${python_bin_dir}:$ENV{PATH}" "${Python3_EXECUTABLE}"
    "${project_dir}/build.py" ${variant} --build-dir "${build_dir}"
  DEPENDS ${sources}
  VERBATIM
  )
# cmake-format: on

execute_process(COMMAND "${Python3_EXECUTABLE}" "${project_dir}/gen_clangd.py")

# images are consumed from another directory
add_custom_target(esp-firmware DEPENDS ${images})
set(ESP_NIC_IMAGES
    ${images}
    PARENT_SCOPE
    )
