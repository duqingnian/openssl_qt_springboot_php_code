cmake_minimum_required(VERSION 3.19)
project(mini_client LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Network Widgets)
set(OPENSSL_ROOT_DIR "D:/LIBS/OpenSSL-3.6.3/StaticRelease")
set(OPENSSL_USE_STATIC_LIBS TRUE)
find_package(OpenSSL REQUIRED)

qt_standard_project_setup()

qt_add_executable(mini_client
    WIN32 MACOSX_BUNDLE
    main.cpp
    MainDialog.cpp
    MainDialog.h
    MainDialog.ui
    OpenSslCrypto.cpp
    OpenSslCrypto.h
)

target_link_libraries(mini_client
    PRIVATE
        Qt::Core
        Qt::Network
        Qt::Widgets
        OpenSSL::Crypto
)

if(WIN32)
    target_link_libraries(mini_client PRIVATE crypt32 ws2_32 advapi32 user32)
endif()

install(TARGETS mini_client
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_app_script(
    TARGET mini_client
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})
