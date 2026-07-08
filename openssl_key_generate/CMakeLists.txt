cmake_minimum_required(VERSION 3.19)
project(openssl_key_generate LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets)

qt_standard_project_setup()

set(OPENSSL_STATIC_ROOT "D:/LIBS/OpenSSL-3.6.3/StaticRelease" CACHE PATH "OpenSSL static build root")

qt_add_executable(openssl_key_generate
    WIN32 MACOSX_BUNDLE
    main.cpp
    MainDialog.cpp
    MainDialog.h
    MainDialog.ui
    app.rc
)

target_include_directories(openssl_key_generate
    PRIVATE
        "${OPENSSL_STATIC_ROOT}/include"
)

target_link_libraries(openssl_key_generate
    PRIVATE
        Qt::Core
        Qt::Widgets
        "${OPENSSL_STATIC_ROOT}/lib/libcrypto.lib"
)

if(WIN32)
    target_link_libraries(openssl_key_generate
        PRIVATE
            crypt32
            ws2_32
            advapi32
            user32
    )
endif()

install(TARGETS openssl_key_generate
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_app_script(
    TARGET openssl_key_generate
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})
