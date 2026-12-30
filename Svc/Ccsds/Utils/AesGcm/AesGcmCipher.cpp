// ======================================================================
// \title  AesGcmCipher.cpp
// \brief  AES-256-GCM one-shot encrypt / decrypt over a preallocated OpenSSL context
// ======================================================================

#include "Svc/Ccsds/Utils/AesGcm/AesGcmCipher.hpp"

#include <openssl/crypto.h>
#include <cstring>

#include "Fw/Types/Assert.hpp"

namespace Svc {
namespace Ccsds {
namespace Utils {

// Build the cipher state once so that a frame operation allocates nothing. Only the key and
// the IV change, and those are supplied per operation by a single EVP_CipherInit_ex.
AesGcmCipher ::AesGcmCipher(Direction direction) : m_direction(direction), m_cipher(nullptr), m_ctx(nullptr) {
    this->m_cipher = EVP_CIPHER_fetch(nullptr, "AES-256-GCM", nullptr);
    FW_ASSERT(this->m_cipher != nullptr);
    this->m_ctx = EVP_CIPHER_CTX_new();
    FW_ASSERT(this->m_ctx != nullptr);

    const int encrypting = (direction == Direction::ENCRYPT) ? 1 : 0;
    int status = EVP_CipherInit_ex(this->m_ctx, this->m_cipher, nullptr, nullptr, nullptr, encrypting);
    FW_ASSERT(status == 1, static_cast<FwAssertArgType>(status));
    status = EVP_CIPHER_CTX_ctrl(this->m_ctx, EVP_CTRL_GCM_SET_IVLEN, static_cast<int>(IV_LEN), nullptr);
    FW_ASSERT(status == 1, static_cast<FwAssertArgType>(status));
}

AesGcmCipher ::~AesGcmCipher() {
    EVP_CIPHER_CTX_free(this->m_ctx);
    EVP_CIPHER_free(this->m_cipher);
}

Svc::Ccsds::SdlsStatus AesGcmCipher ::encrypt(Svc::Ccsds::SdlsKeyBuffer& key,
                                              Fw::ConstByteArray iv,
                                              Fw::ConstByteArray aad,
                                              Fw::ConstByteArray plaintext,
                                              Fw::ByteArray ciphertext,
                                              Fw::ByteArray tag) {
    FW_ASSERT(this->m_direction == Direction::ENCRYPT);
    FW_ASSERT(ciphertext.size >= plaintext.size, static_cast<FwAssertArgType>(ciphertext.size),
              static_cast<FwAssertArgType>(plaintext.size));
    FW_ASSERT(tag.size == TAG_LEN, static_cast<FwAssertArgType>(tag.size));
    FW_ASSERT((plaintext.size == 0) || ((plaintext.bytes != nullptr) && (ciphertext.bytes != nullptr)));
    FW_ASSERT(tag.bytes != nullptr);

    const InitStatus initStatus = this->init(key, iv, aad);
    if (initStatus == InitStatus::BAD_KEY) {
        return Svc::Ccsds::SdlsStatus::KEY_ERROR;
    }

    int len = 0;
    int cipherLen = 0;
    bool ok = (initStatus == InitStatus::OK) && (plaintext.size <= MAX_DATA_LEN);
    // A null output would switch EVP_CipherUpdate into AAD mode, so an empty payload skips it
    if (ok && (plaintext.size > 0)) {
        ok = (EVP_CipherUpdate(this->m_ctx, ciphertext.bytes, &len, plaintext.bytes,
                               static_cast<int>(plaintext.size)) == 1);
        cipherLen = len;
    }
    if (ok) {
        ok = (EVP_CipherFinal_ex(this->m_ctx, ciphertext.bytes + cipherLen, &len) == 1);
    }
    if (ok) {
        cipherLen += len;
        // GCM is a stream mode, so the ciphertext is exactly as long as the plaintext
        FW_ASSERT(static_cast<FwSizeType>(cipherLen) == plaintext.size, static_cast<FwAssertArgType>(cipherLen));
        ok = (EVP_CIPHER_CTX_ctrl(this->m_ctx, EVP_CTRL_GCM_GET_TAG, static_cast<int>(TAG_LEN), tag.bytes) == 1);
    }
    return ok ? Svc::Ccsds::SdlsStatus::SUCCESS : Svc::Ccsds::SdlsStatus::ENCRYPTION_FAILURE;
}

Svc::Ccsds::SdlsStatus AesGcmCipher ::decrypt(Svc::Ccsds::SdlsKeyBuffer& key,
                                              Fw::ConstByteArray iv,
                                              Fw::ConstByteArray aad,
                                              Fw::ByteArray data,
                                              Fw::ConstByteArray tag) {
    FW_ASSERT(this->m_direction == Direction::DECRYPT);
    FW_ASSERT(tag.size == TAG_LEN, static_cast<FwAssertArgType>(tag.size));
    FW_ASSERT((data.size == 0) || (data.bytes != nullptr));
    FW_ASSERT(tag.bytes != nullptr);

    const InitStatus initStatus = this->init(key, iv, aad);
    if (initStatus == InitStatus::BAD_KEY) {
        return Svc::Ccsds::SdlsStatus::KEY_ERROR;
    }

    int len = 0;
    int plainLen = 0;
    bool ok = (initStatus == InitStatus::OK) && (data.size <= MAX_DATA_LEN);
    // A null output would switch EVP_CipherUpdate into AAD mode, so an empty payload skips it
    if (ok && (data.size > 0)) {
        ok = (EVP_CipherUpdate(this->m_ctx, data.bytes, &len, data.bytes, static_cast<int>(data.size)) == 1);
        plainLen = len;
    }
    if (ok) {
        // The tag is only read; OpenSSL's control interface takes it as a non-const void*, so
        // it is copied rather than casting constness away
        U8 expectedTag[TAG_LEN];
        (void)::memcpy(expectedTag, tag.bytes, TAG_LEN);
        ok = (EVP_CIPHER_CTX_ctrl(this->m_ctx, EVP_CTRL_GCM_SET_TAG, static_cast<int>(TAG_LEN), expectedTag) == 1);
    }
    if (!ok) {
        return Svc::Ccsds::SdlsStatus::DECRYPTION_FAILURE;
    }

    // Verify the MAC
    const int finalStatus = EVP_CipherFinal_ex(this->m_ctx, data.bytes + plainLen, &len);
    if (finalStatus != 1) {
        return Svc::Ccsds::SdlsStatus::MAC_VERIFICATION_FAILURE;
    }
    FW_ASSERT(len == 0, static_cast<FwAssertArgType>(len));
    FW_ASSERT(static_cast<FwSizeType>(plainLen) == data.size, static_cast<FwAssertArgType>(plainLen));
    return Svc::Ccsds::SdlsStatus::SUCCESS;
}

AesGcmCipher::InitStatus AesGcmCipher ::init(Svc::Ccsds::SdlsKeyBuffer& key,
                                             Fw::ConstByteArray iv,
                                             Fw::ConstByteArray aad) {
    FW_ASSERT(iv.size == IV_LEN, static_cast<FwAssertArgType>(iv.size));
    FW_ASSERT(iv.bytes != nullptr);
    FW_ASSERT((aad.size == 0) || (aad.bytes != nullptr));

    // A wrong-sized key would run the cipher under the wrong material rather than failing
    InitStatus status = (key.getSize() == KEY_LEN) ? InitStatus::OK : InitStatus::BAD_KEY;
    if ((status == InitStatus::OK) && (aad.size > MAX_DATA_LEN)) {
        status = InitStatus::CIPHER_FAILURE;
    }
    // Passing a null cipher re-keys the context the constructor built, reusing the algorithm,
    // direction, and IV length already set, which is what keeps this path allocation-free
    if (status == InitStatus::OK) {
        const int rekeyStatus = EVP_CipherInit_ex(this->m_ctx, nullptr, nullptr, key.getBuffAddr(), iv.bytes, -1);
        if (rekeyStatus != 1) {
            status = InitStatus::CIPHER_FAILURE;
        }
    }
    // The caller's copy is dead whether or not the re-key succeeded; wipe all of it so the key
    // cannot be recovered from a memory dump
    OPENSSL_cleanse(key.getBuffAddr(), key.getCapacity());
    // A null output makes EVP_CipherUpdate absorb its input as AAD; it must precede the payload
    if ((status == InitStatus::OK) && (aad.size > 0)) {
        int len = 0;
        const int aadStatus = EVP_CipherUpdate(this->m_ctx, nullptr, &len, aad.bytes, static_cast<int>(aad.size));
        if (aadStatus != 1) {
            status = InitStatus::CIPHER_FAILURE;
        }
    }
    return status;
}

}  // namespace Utils
}  // namespace Ccsds
}  // namespace Svc
