####
# F Prime CMakeLists.txt:
#
# SOURCES: list of source files (to be compiled)
# AUTOCODER_INPUTS: list of files to be passed to the autocoders
# DEPENDS: list of libraries that this module depends on
#
# More information in the F´ CMake API documentation:
# https://fprime.jpl.nasa.gov/devel/docs/reference/api/cmake/API/
#
####

# Shared AES-256-GCM cipher for the SDLS encryptor and decryptor - only add if OpenSSL is
# available and usable by the active toolchain
find_package(OpenSSL 3.0)

if (OPENSSL_FOUND)
    include(CheckCXXSourceCompiles)
    set(CMAKE_REQUIRED_LIBRARIES OpenSSL::Crypto)
    check_cxx_source_compiles("
        #include <openssl/evp.h>
        int main() { EVP_CIPHER_CTX_free(EVP_CIPHER_CTX_new()); return 0; }"
        FPRIME_OPENSSL_CRYPTO_USABLE
    )
    unset(CMAKE_REQUIRED_LIBRARIES)
endif()

if (NOT OPENSSL_FOUND OR NOT FPRIME_OPENSSL_CRYPTO_USABLE)
    message(STATUS "Unable to add Svc_Ccsds_Utils_AesGcm. OpenSSL 3.0 not found for the target toolchain")
    return()
endif()

register_fprime_library(
  SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/AesGcmCipher.cpp"
  HEADERS
    "${CMAKE_CURRENT_LIST_DIR}/AesGcmCipher.hpp"
  DEPENDS
    Svc_Ccsds_Types
    OpenSSL::Crypto
)

### Unit Tests ###
register_fprime_ut(
  SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/AesGcmCipherTest.cpp"
  DEPENDS
    Svc_Ccsds_Utils_AesGcm
    OpenSSL::Crypto
)
