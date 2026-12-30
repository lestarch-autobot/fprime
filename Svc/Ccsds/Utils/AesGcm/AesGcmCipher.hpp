// ======================================================================
// \title  AesGcmCipher.hpp
// \brief  AES-256-GCM one-shot encrypt / decrypt over a preallocated OpenSSL context
// ======================================================================

#ifndef Svc_Ccsds_Utils_AesGcmCipher_HPP
#define Svc_Ccsds_Utils_AesGcmCipher_HPP

#include <openssl/evp.h>

#include "Fw/FPrimeBasicTypes.hpp"
#include "Fw/Types/ByteArray.hpp"
#include "Fw/Types/ConstByteArray.hpp"
#include "Svc/Ccsds/Types/FppConstantsAc.hpp"
#include "Svc/Ccsds/Types/SdlsKeyBuffer.hpp"
#include "Svc/Ccsds/Types/SdlsStatusEnumAc.hpp"

namespace Svc {

namespace Ccsds {

namespace Utils {

//! Owns one AES-256-GCM cipher context for the lifetime of the object, so a frame operation
//! only re-keys it and allocates nothing. The SDLS AES-GCM encryptor and decryptor each hold
//! their own instance; an instance is not safe to use from two threads at once.
class AesGcmCipher final {
  public:
    //! Length of an AES-256 key, in bytes
    static constexpr FwSizeType KEY_LEN = static_cast<FwSizeType>(Svc::Ccsds::SdlsAesGcmKeySize);
    //! Length of the AES-GCM initialization vector, in bytes
    static constexpr FwSizeType IV_LEN = static_cast<FwSizeType>(Svc::Ccsds::SdlsAesGcmIvSize);
    //! Length of the AES-GCM authentication tag (the SDLS MAC), in bytes
    static constexpr FwSizeType TAG_LEN = static_cast<FwSizeType>(Svc::Ccsds::SdlsAesGcmMacSize);
    //! Largest AAD or payload accepted by one operation, in bytes: OpenSSL takes lengths as int
    static constexpr FwSizeType MAX_DATA_LEN = 0x7FFFFFFF;

    static_assert(KEY_LEN <= SdlsCfg::MAX_SDLS_KEY_SIZE, "SdlsKeyBuffer must be able to hold an AES-256 key");

    //! Which primitive the context is initialized for
    enum class Direction {
        ENCRYPT,
        DECRYPT,
    };

    //! Fetch the algorithm and build the context; asserts if OpenSSL cannot supply AES-256-GCM
    explicit AesGcmCipher(Direction direction);

    //! Free the context and the fetched algorithm
    ~AesGcmCipher();

    AesGcmCipher(const AesGcmCipher&) = delete;
    AesGcmCipher& operator=(const AesGcmCipher&) = delete;
    AesGcmCipher(AesGcmCipher&&) = delete;
    AesGcmCipher& operator=(AesGcmCipher&&) = delete;

    //! Encrypt plaintext under key and iv, authenticating aad, writing ciphertext and tag.
    //!
    //! The whole key buffer is wiped before returning, on every path. The caller must never
    //! present the same (key, iv) pair twice: a repeated IV under one key breaks AES-GCM.
    //! On any status other than SUCCESS the contents of ciphertext and tag are unspecified
    //! and must not be transmitted.
    //!
    //! \return SUCCESS; KEY_ERROR for a key that is not KEY_LEN bytes, in which case neither
    //!         the key nor the IV reached the cipher; ENCRYPTION_FAILURE if aad or plaintext
    //!         exceeds MAX_DATA_LEN or the cipher fails
    Svc::Ccsds::SdlsStatus encrypt(Svc::Ccsds::SdlsKeyBuffer& key,  //!< KEY_LEN-byte key, wiped on return
                                   Fw::ConstByteArray iv,           //!< IV_LEN bytes
                                   Fw::ConstByteArray aad,          //!< Additional authenticated data
                                   Fw::ConstByteArray plaintext,    //!< Data to encrypt
                                   Fw::ByteArray ciphertext,        //!< Receives plaintext.size bytes
                                   Fw::ByteArray tag                //!< Receives TAG_LEN bytes
    );

    //! Decrypt data in place under key and iv, then verify tag over aad and the ciphertext.
    //!
    //! The whole key buffer is wiped before returning, on every path. On KEY_ERROR data is
    //! untouched; on DECRYPTION_FAILURE or MAC_VERIFICATION_FAILURE data may hold
    //! unauthenticated output rather than the ciphertext and must be discarded.
    //!
    //! \return SUCCESS; KEY_ERROR for a key that is not KEY_LEN bytes; DECRYPTION_FAILURE if
    //!         aad or data exceeds MAX_DATA_LEN or the cipher fails before the tag is checked;
    //!         MAC_VERIFICATION_FAILURE if the tag does not authenticate aad and the ciphertext
    Svc::Ccsds::SdlsStatus decrypt(Svc::Ccsds::SdlsKeyBuffer& key,  //!< KEY_LEN-byte key, wiped on return
                                   Fw::ConstByteArray iv,           //!< IV_LEN bytes
                                   Fw::ConstByteArray aad,          //!< Additional authenticated data
                                   Fw::ByteArray data,              //!< Ciphertext, replaced by plaintext
                                   Fw::ConstByteArray tag           //!< TAG_LEN-byte tag to verify
    );

  private:
    //! Outcome of init()
    enum class InitStatus {
        OK,             //!< Context keyed and AAD absorbed
        BAD_KEY,        //!< Key is not KEY_LEN bytes; the cipher was not touched
        CIPHER_FAILURE  //!< AAD too long, or OpenSSL refused the key, IV, or AAD
    };

    //! Re-key the context with key and iv, wipe the key, and absorb the AAD
    InitStatus init(Svc::Ccsds::SdlsKeyBuffer& key, Fw::ConstByteArray iv, Fw::ConstByteArray aad);

    //! Whether the context was built for encryption or decryption
    const Direction m_direction;

    //! AES-256-GCM implementation, fetched once at construction
    EVP_CIPHER* m_cipher;

    //! Cipher context, created once at construction and re-keyed per operation
    EVP_CIPHER_CTX* m_ctx;
};

}  // namespace Utils

}  // namespace Ccsds

}  // namespace Svc

#endif
