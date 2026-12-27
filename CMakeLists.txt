cmake_minimum_required(VERSION 3.21)
project(vMAR_Image VERSION 0.5.0 LANGUAGES C)

include(GNUInstallDirs)
include(CTest)
include(CMakePackageConfigHelpers)

set(CMAKE_C_STANDARD 23)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(VMAR_IMAGE_BUILD_TESTS "Build IMG-F1 through IMG-F4.2 contract tests" ON)
set(VMAR_IMAGE_ML_OBSERVER_LIBRARY "" CACHE FILEPATH "Optional native vMAR.ML shared library for O5-F12 integration test")
option(VMAR_IMAGE_BUILD_SHARED "Build optional shared library for parity tools" OFF)

# Ecosystem learning dependency. The image library never implements a second
# centroid/softmax/learning engine.
find_package(vmar_prototypes 0.3.5 CONFIG REQUIRED)
find_package(ZLIB REQUIRED) # PNG/DEFLATE transport; never a learning engine.

set(VMAR_IMAGE_SOURCES src/stream.c src/features3232.c src/png3232.c src/dataset3232.c src/evaluation.c src/decision3232.c src/features_multi.c src/png_multi.c src/exploration.c src/persistence.c src/interpretation.c)
add_library(vmar_image STATIC ${VMAR_IMAGE_SOURCES})
add_library(vmar_image::image ALIAS vmar_image)
set_target_properties(vmar_image PROPERTIES EXPORT_NAME image)
target_include_directories(vmar_image PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_link_libraries(vmar_image PUBLIC vmar_prototypes::prototypes ZLIB::ZLIB)
if(NOT MSVC)
  target_link_libraries(vmar_image PUBLIC m)
endif()
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(vmar_image PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

if(VMAR_IMAGE_BUILD_SHARED)
  add_library(vmar_image_shared SHARED ${VMAR_IMAGE_SOURCES})
  set_target_properties(vmar_image_shared PROPERTIES OUTPUT_NAME vmar_image)
  target_include_directories(vmar_image_shared PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
  target_link_libraries(vmar_image_shared PUBLIC vmar_prototypes::prototypes ZLIB::ZLIB)
  if(NOT MSVC)
    target_link_libraries(vmar_image_shared PUBLIC m)
  endif()
  if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(vmar_image_shared PRIVATE -Wall -Wextra -Wpedantic -Werror)
  endif()
endif()

  add_executable(img_f4_2_r2_o_experiment examples/img_f4_2_r2_o_experiment.c)
  target_link_libraries(img_f4_2_r2_o_experiment PRIVATE vmar_image::image)
  if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(img_f4_2_r2_o_experiment PRIVATE -Wall -Wextra -Wpedantic -Werror)
  endif()
add_executable(vmar_image_snapshot examples/vmar_image_snapshot.c)
target_link_libraries(vmar_image_snapshot PRIVATE vmar_image::image)
add_executable(vmar_image_checkpoint examples/vmar_image_checkpoint.c)
target_link_libraries(vmar_image_checkpoint PRIVATE vmar_image::image)
install(TARGETS vmar_image_checkpoint RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(TARGETS vmar_image_snapshot RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(TARGETS img_f4_2_r2_o_experiment RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES scripts/vmar_image_policy_library.py examples/o5f56_request.json scripts/vmar_image_intervention.py examples/o5f34_request.json scripts/vmar_image_observation.py scripts/vmar_image_revisions.py scripts/vmar_image_catalog.py scripts/demo_o5_catalog.py examples/o4_profiles.json scripts/archive_o4_models.py scripts/observe_o4_vmar_ml.py scripts/vmar_image_explore.py scripts/run_img_f4_2_r2_o4.py scripts/run_img_f4_2_r2_o3.py scripts/run_img_f4_2_r2_o2.py scripts/run_img_f4_2_r2_o.py scripts/run_img_f4_2_r2_selection.py DESTINATION ${CMAKE_INSTALL_DATADIR}/vmar_image/explore)

if(BUILD_TESTING AND VMAR_IMAGE_BUILD_TESTS)
  add_executable(test_img_persistence examples/consumer_persistence.c)
  target_link_libraries(test_img_persistence PRIVATE vmar_image::image)
  add_test(NAME img_o5_public_persistence_contracts COMMAND test_img_persistence)
  add_executable(test_img_exploration tests/test_exploration.c)
  target_link_libraries(test_img_exploration PRIVATE vmar_image::image)
  add_test(NAME img_o4_public_exploration_contracts COMMAND test_img_exploration)
  add_executable(test_img_f1_features tests/test_features3232.c)
  target_link_libraries(test_img_f1_features PRIVATE vmar_image::image)
  add_test(NAME img_f1_feature_contracts COMMAND test_img_f1_features)

  add_executable(img3232_prototypes examples/img3232_prototypes.c)
  target_link_libraries(img3232_prototypes PRIVATE vmar_image::image)
  add_test(NAME img_f1_prototypes_consumer COMMAND img3232_prototypes)

  add_executable(test_img_f2_pipeline tests/test_img_f2_pipeline.c)
  target_link_libraries(test_img_f2_pipeline PRIVATE vmar_image::image)
  add_test(NAME img_f2_dataset_and_normalization COMMAND test_img_f2_pipeline)

  add_executable(img3232_experiment examples/img3232_experiment.c)
  target_link_libraries(img3232_experiment PRIVATE vmar_image::image)

  add_executable(test_img_f3_pipeline tests/test_img_f3_pipeline.c)
  target_link_libraries(test_img_f3_pipeline PRIVATE vmar_image::image)
  add_test(NAME img_f3_decision_and_human_review COMMAND test_img_f3_pipeline)

  add_executable(test_img_f4_multires tests/test_img_f4_multires.c)
  target_link_libraries(test_img_f4_multires PRIVATE vmar_image::image)
  add_test(NAME img_f4_multires_feature_contracts COMMAND test_img_f4_multires)

  add_executable(img_multires_prototypes examples/img_multires_prototypes.c)
  target_link_libraries(img_multires_prototypes PRIVATE vmar_image::image)

  add_executable(img_f4_2_real_experiment examples/img_f4_2_real_experiment.c)
  target_link_libraries(img_f4_2_real_experiment PRIVATE vmar_image::image)

  add_executable(img_f4_2_r2_experiment examples/img_f4_2_r2_experiment.c)
  target_link_libraries(img_f4_2_r2_experiment PRIVATE vmar_image::image)



  add_executable(img3232_decision_experiment examples/img3232_decision_experiment.c)
  target_link_libraries(img3232_decision_experiment PRIVATE vmar_image::image)
  add_executable(emit_img_f4_2_r2_o3 tests/emit_img_f4_2_r2_o3.c)
  target_link_libraries(emit_img_f4_2_r2_o3 PRIVATE vmar_image::image)
  add_test(NAME img_f4_2_r2_o3_natural_contracts COMMAND emit_img_f4_2_r2_o3)
  find_package(Python3 QUIET COMPONENTS Interpreter)
  if(Python3_Interpreter_FOUND)
    add_test(NAME img_o5_snapshot_archive_fresh_process COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/scripts/test_img_o5_archive.py --binary $<TARGET_FILE:img_f4_2_r2_o_experiment> --reader $<TARGET_FILE:vmar_image_snapshot>)
    add_test(NAME img_o5e_persistent_continuation COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/scripts/test_img_o5e_revisions.py --binary $<TARGET_FILE:img_f4_2_r2_o_experiment> --reader $<TARGET_FILE:vmar_image_snapshot> --checkpoint-reader $<TARGET_FILE:vmar_image_checkpoint>)
    if(VMAR_IMAGE_ML_OBSERVER_LIBRARY)
      add_test(NAME img_o5f12_confirmed_revision_observation COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/scripts/test_img_o5e_revisions.py --binary $<TARGET_FILE:img_f4_2_r2_o_experiment> --reader $<TARGET_FILE:vmar_image_snapshot> --checkpoint-reader $<TARGET_FILE:vmar_image_checkpoint> --ml-library ${VMAR_IMAGE_ML_OBSERVER_LIBRARY})
    endif()
    if(VMAR_IMAGE_ML_OBSERVER_LIBRARY)
      add_test(NAME img_o5f34_bounded_intervention COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/scripts/test_img_o5e_revisions.py --binary $<TARGET_FILE:img_f4_2_r2_o_experiment> --reader $<TARGET_FILE:vmar_image_snapshot> --checkpoint-reader $<TARGET_FILE:vmar_image_checkpoint> --ml-library ${VMAR_IMAGE_ML_OBSERVER_LIBRARY} --intervention)
      add_test(NAME img_o5f56_policy_library COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/scripts/test_img_o5e_revisions.py --binary $<TARGET_FILE:img_f4_2_r2_o_experiment> --reader $<TARGET_FILE:vmar_image_snapshot> --checkpoint-reader $<TARGET_FILE:vmar_image_checkpoint> --ml-library ${VMAR_IMAGE_ML_OBSERVER_LIBRARY} --intervention --policy-library)
    endif()
    add_test(NAME img_o5_catalog_and_interpretation COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/scripts/test_img_o5_catalog.py --binary $<TARGET_FILE:img_f4_2_r2_o_experiment> --reader $<TARGET_FILE:vmar_image_snapshot>)
    add_test(NAME img_o4_robust_functional_exploration COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/scripts/test_img_f4_2_r2_o4.py --binary $<TARGET_FILE:img_f4_2_r2_o_experiment>)
    add_test(NAME img_f4_2_r2_o3_independent_python_oracle
      COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/reference/compare_img_f4_2_r2_o3.py $<TARGET_FILE:emit_img_f4_2_r2_o3>)
    add_test(NAME img_f4_2_r2_o3_stability_protocol
      COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/scripts/test_img_f4_2_r2_o3.py --binary $<TARGET_FILE:img_f4_2_r2_o_experiment>)
    add_test(NAME img_f2_end_to_end_integration
      COMMAND ${Python3_EXECUTABLE}
              ${CMAKE_CURRENT_SOURCE_DIR}/scripts/test_img_f2_integration.py
              --binary $<TARGET_FILE:img3232_experiment>)
    add_test(NAME img_f3_calibrated_decision_integration
      COMMAND ${Python3_EXECUTABLE}
              ${CMAKE_CURRENT_SOURCE_DIR}/scripts/test_img_f3_integration.py
              --binary $<TARGET_FILE:img3232_decision_experiment>)
    if(VMAR_IMAGE_BUILD_SHARED)
      add_test(NAME img_f4_multires_png_and_prototypes
        COMMAND ${Python3_EXECUTABLE}
                ${CMAKE_CURRENT_SOURCE_DIR}/scripts/test_img_f4_integration.py
                --binary $<TARGET_FILE:img_multires_prototypes>
                --library $<TARGET_FILE:vmar_image_shared>)
    endif()
    add_test(NAME img_f4_2_manifest_audit_and_real_data_protocol
      COMMAND ${Python3_EXECUTABLE}
              ${CMAKE_CURRENT_SOURCE_DIR}/scripts/test_img_f4_2_integration.py
              --binary $<TARGET_FILE:img_f4_2_real_experiment>)
    add_test(NAME img_f4_2_r2_o_development_only
      COMMAND ${Python3_EXECUTABLE}
              ${CMAKE_CURRENT_SOURCE_DIR}/scripts/test_img_f4_2_r2_o_integration.py
              --binary $<TARGET_FILE:img_f4_2_r2_experiment>
              --optimizer $<TARGET_FILE:img_f4_2_r2_o_experiment>)
    add_test(NAME img_f4_2_r2_sealed_selection_protocol
      COMMAND ${Python3_EXECUTABLE}
              ${CMAKE_CURRENT_SOURCE_DIR}/scripts/test_img_f4_2_r2_integration.py
              --binary $<TARGET_FILE:img_f4_2_r2_experiment>)
  endif()
endif()

install(TARGETS vmar_image EXPORT vmar_imageTargets
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
if(VMAR_IMAGE_BUILD_SHARED)
  install(TARGETS vmar_image_shared
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()
install(DIRECTORY include/vmar_image DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(EXPORT vmar_imageTargets FILE vmar_imageTargets.cmake
  NAMESPACE vmar_image:: DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/vmar_image)
configure_package_config_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/cmake/vmar_imageConfig.cmake.in
  ${CMAKE_CURRENT_BINARY_DIR}/vmar_imageConfig.cmake
  INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/vmar_image)
write_basic_package_version_file(
  ${CMAKE_CURRENT_BINARY_DIR}/vmar_imageConfigVersion.cmake
  VERSION ${PROJECT_VERSION} COMPATIBILITY SameMajorVersion)
install(FILES
  ${CMAKE_CURRENT_BINARY_DIR}/vmar_imageConfig.cmake
  ${CMAKE_CURRENT_BINARY_DIR}/vmar_imageConfigVersion.cmake
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/vmar_image)
install(FILES README.md README.es.md LICENSE
  DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/vmar_image)
install(DIRECTORY docs/ DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/vmar_image/docs)
install(FILES CHANGELOG.md CITATION.cff DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/vmar_image)
install(FILES examples/public/CMakeLists.txt examples/public/recognize_and_observe.c examples/public/use_policy_library.py
  DESTINATION ${CMAKE_INSTALL_DATADIR}/vmar_image/examples)

# Optional frozen MLP projection. Keeps the visual core independent of MLP.
option(VMAR_IMAGE_BUILD_MLP_ADAPTER "Build optional MLP projection adapter" OFF)
if(VMAR_IMAGE_BUILD_MLP_ADAPTER)
  find_path(VMAR_MLP_INCLUDE_DIR vmar_mlp/mlp.h REQUIRED)
  find_library(VMAR_MLP_LIBRARY NAMES vmar_mlp REQUIRED)
  add_library(vmar_image_mlp SHARED adapters/mlp/image_mlp.c)
  target_include_directories(vmar_image_mlp PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/adapters/mlp>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}> PRIVATE ${VMAR_MLP_INCLUDE_DIR})
  target_link_libraries(vmar_image_mlp PRIVATE ${VMAR_MLP_LIBRARY})
  install(TARGETS vmar_image_mlp LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
  install(FILES adapters/mlp/image_mlp.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/vmar_image)
  if(BUILD_TESTING)
    add_executable(test_image_mlp tests/stream/test_mlp.c)
    target_link_libraries(test_image_mlp PRIVATE vmar_image_mlp)
    add_test(NAME img_s05_mlp_projection COMMAND test_image_mlp)
  endif()
endif()
if(BUILD_TESTING AND VMAR_IMAGE_BUILD_TESTS)
  add_executable(test_image_stream tests/stream/test_stream.c)
  target_link_libraries(test_image_stream PRIVATE vmar_image::image)
  add_test(NAME img_s03_s04_s07_stream COMMAND test_image_stream)
endif()

option(VMAR_IMAGE_BUILD_ADTR_ADAPTER "Build optional ADTR and ML observation adapter" OFF)
if(VMAR_IMAGE_BUILD_ADTR_ADAPTER)
  find_path(VMAR_ADTR_INCLUDE_DIR vmar_adtr/trajectory.h REQUIRED)
  find_path(VMAR_ML_INCLUDE_DIR vmar_ml/metrics.h REQUIRED)
  find_library(VMAR_ADTR_LIBRARY NAMES vmar_adtr REQUIRED)
  find_library(VMAR_ML_LIBRARY NAMES vmar_ml REQUIRED)
  add_library(vmar_image_adtr SHARED adapters/adtr/image_adtr.c)
  target_include_directories(vmar_image_adtr PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/adapters/adtr>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}> PRIVATE
    ${VMAR_ADTR_INCLUDE_DIR} ${VMAR_ML_INCLUDE_DIR})
  target_link_libraries(vmar_image_adtr PRIVATE ${VMAR_ADTR_LIBRARY} ${VMAR_ML_LIBRARY})
  install(TARGETS vmar_image_adtr LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
  install(FILES adapters/adtr/image_adtr.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/vmar_image)
  if(BUILD_TESTING)
    add_executable(test_image_adtr tests/stream/test_adtr.c)
    target_link_libraries(test_image_adtr PRIVATE vmar_image_adtr)
    add_test(NAME img_s06_adtr_observation COMMAND test_image_adtr)
  endif()
endif()

option(VMAR_IMAGE_BUILD_ECOSYSTEM_TESTS "Build installed-provider integration consumer" OFF)
if(VMAR_IMAGE_BUILD_ECOSYSTEM_TESTS AND BUILD_TESTING)
  foreach(provider IN ITEMS signal estobs equdif identsys ctrlmov plantray numalg)
    find_path(IMAGE_${provider}_INC vmar_${provider}/${provider}.h REQUIRED)
    find_library(IMAGE_${provider}_LIB NAMES vmar_${provider} REQUIRED)
    list(APPEND IMAGE_PROVIDER_INCLUDES ${IMAGE_${provider}_INC})
    list(APPEND IMAGE_PROVIDER_LIBS ${IMAGE_${provider}_LIB})
  endforeach()
  add_executable(test_image_ecosystem tests/stream/test_ecosystem.c)
  target_include_directories(test_image_ecosystem PRIVATE ${IMAGE_PROVIDER_INCLUDES})
  target_link_libraries(test_image_ecosystem PRIVATE ${IMAGE_PROVIDER_LIBS} m)
  add_test(NAME img_s07_s08_ecosystem_consumer COMMAND test_image_ecosystem)
endif()
