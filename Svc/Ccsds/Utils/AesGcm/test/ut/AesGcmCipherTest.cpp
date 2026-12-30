// ======================================================================
// \title  AesGcmCipherTest.cpp
// \brief  Unit tests for the shared AES-256-GCM cipher
// ======================================================================

#include <gtest/gtest.h>
#include <cstring>

#include "Svc/Ccsds/Utils/AesGcm/AesGcmCipher.hpp"
#include "Svc/Ccsds/Utils/SdlsAad.hpp"
#include "Svc/Ccsds/Utils/SdlsIvSequence.hpp"

namespace {

using Svc::Ccsds::SdlsIv;
using Svc::Ccsds::SdlsKeyBuffer;
using Svc::Ccsds::SdlsStatus;
using Svc::Ccsds::Utils::AesGcmCipher;
using Svc::Ccsds::Utils::SdlsIvSequence;
using Svc::Ccsds::Utils::SdlsTcAad;
using Svc::Ccsds::Utils::SdlsTmAad;

// ----------------------------------------------------------------------
// Known-answer vector, shared with the AesGcmDecryptor unit test
// ----------------------------------------------------------------------

const U8 KAT_KEY[AesGcmCipher::KEY_LEN] = {0x40, 0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A,
                                           0x4B, 0x4C, 0x4D, 0x4E, 0x4F, 0x50, 0x51, 0x52, 0x53, 0x54, 0x55,
                                           0x56, 0x57, 0x58, 0x59, 0x5A, 0x5B, 0x5C, 0x5D, 0x5E, 0x5F};

const U8 KAT_IV[AesGcmCipher::IV_LEN] = {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B};

const U8 KAT_PLAINTEXT[28] = {0x53, 0x44, 0x4C, 0x53, 0x20, 0x41, 0x45, 0x53, 0x2D, 0x32, 0x35, 0x36, 0x2D, 0x47,
                              0x43, 0x4D, 0x20, 0x4B, 0x41, 0x54, 0x20, 0x70, 0x61, 0x79, 0x6C, 0x6F, 0x61, 0x64};

//! Ciphertext for KAT_PLAINTEXT under KAT_KEY and KAT_IV
const U8 KAT_CIPHERTEXT[28] = {0x69, 0x41, 0x20, 0x2B, 0x57, 0xCD, 0x01, 0xF3, 0xEF, 0x20, 0xB5, 0xF4, 0x95, 0xAA,
                               0x8F, 0xF6, 0xA3, 0x8F, 0x6C, 0x5D, 0x4C, 0x3C, 0xCC, 0x2A, 0x82, 0x4F, 0x89, 0xF2};

//! MAC over the above with the TC AAD for VC 5, SPI 0x1234
const U8 KAT_MAC[AesGcmCipher::TAG_LEN] = {0xC4, 0xB0, 0x91, 0x03, 0x7F, 0xA7, 0xA4, 0xAB,
                                           0xD7, 0x25, 0xCB, 0xA2, 0xE8, 0x24, 0x08, 0xA6};

const U8 KAT_VC_ID = 5;
const U16 KAT_SPI = 0x1234;

// ----------------------------------------------------------------------
// Independent vector: test case 16 of McGrew and Viega, "The Galois/Counter Mode of Operation
// (GCM)", the AES-256 case with a 96-bit IV and AAD. Not derived from this implementation.
// ----------------------------------------------------------------------

const U8 GCM16_KEY[AesGcmCipher::KEY_LEN] = {
    0xFE, 0xFF, 0xE9, 0x92, 0x86, 0x65, 0x73, 0x1C, 0x6D, 0x6A, 0x8F, 0x94, 0x67, 0x30, 0x83, 0x08,
    0xFE, 0xFF, 0xE9, 0x92, 0x86, 0x65, 0x73, 0x1C, 0x6D, 0x6A, 0x8F, 0x94, 0x67, 0x30, 0x83, 0x08,
};

const U8 GCM16_IV[AesGcmCipher::IV_LEN] = {
    0xCA, 0xFE, 0xBA, 0xBE, 0xFA, 0xCE, 0xDB, 0xAD, 0xDE, 0xCA, 0xF8, 0x88,
};

const U8 GCM16_AAD[20] = {
    0xFE, 0xED, 0xFA, 0xCE, 0xDE, 0xAD, 0xBE, 0xEF, 0xFE, 0xED,
    0xFA, 0xCE, 0xDE, 0xAD, 0xBE, 0xEF, 0xAB, 0xAD, 0xDA, 0xD2,
};

const U8 GCM16_PLAINTEXT[60] = {
    0xD9, 0x31, 0x32, 0x25, 0xF8, 0x84, 0x06, 0xE5, 0xA5, 0x59, 0x09, 0xC5, 0xAF, 0xF5, 0x26,
    0x9A, 0x86, 0xA7, 0xA9, 0x53, 0x15, 0x34, 0xF7, 0xDA, 0x2E, 0x4C, 0x30, 0x3D, 0x8A, 0x31,
    0x8A, 0x72, 0x1C, 0x3C, 0x0C, 0x95, 0x95, 0x68, 0x09, 0x53, 0x2F, 0xCF, 0x0E, 0x24, 0x49,
    0xA6, 0xB5, 0x25, 0xB1, 0x6A, 0xED, 0xF5, 0xAA, 0x0D, 0xE6, 0x57, 0xBA, 0x63, 0x7B, 0x39,
};

const U8 GCM16_CIPHERTEXT[60] = {
    0x52, 0x2D, 0xC1, 0xF0, 0x99, 0x56, 0x7D, 0x07, 0xF4, 0x7F, 0x37, 0xA3, 0x2A, 0x84, 0x42,
    0x7D, 0x64, 0x3A, 0x8C, 0xDC, 0xBF, 0xE5, 0xC0, 0xC9, 0x75, 0x98, 0xA2, 0xBD, 0x25, 0x55,
    0xD1, 0xAA, 0x8C, 0xB0, 0x8E, 0x48, 0x59, 0x0D, 0xBB, 0x3D, 0xA7, 0xB0, 0x8B, 0x10, 0x56,
    0x82, 0x88, 0x38, 0xC5, 0xF6, 0x1E, 0x63, 0x93, 0xBA, 0x7A, 0x0A, 0xBC, 0xC9, 0xF6, 0x62,
};

const U8 GCM16_TAG[AesGcmCipher::TAG_LEN] = {
    0x76, 0xFC, 0x6E, 0xCE, 0x0F, 0x4E, 0x17, 0x68, 0xCD, 0xDF, 0x88, 0x53, 0xBB, 0x2D, 0x55, 0x1B,
};

//! The key, as the components receive it from the key manager
SdlsKeyBuffer loadKey(const U8* bytes, FwSizeType len) {
    SdlsKeyBuffer key;
    (void)::memcpy(key.getBuffAddr(), bytes, static_cast<size_t>(len));
    const Fw::SerializeStatus status = key.setBuffLen(len);
    FW_ASSERT(status == Fw::FW_SERIALIZE_OK, static_cast<FwAssertArgType>(status));
    return key;
}

//! The key buffer holds only zeros
bool keyIsWiped(const SdlsKeyBuffer& key) {
    const U8* const bytes = key.getBuffAddr();
    for (FwSizeType i = 0; i < key.getCapacity(); i++) {
        if (bytes[i] != 0) {
            return false;
        }
    }
    return true;
}

//! Outcome of one decryption of the known-answer frame
struct KatDecryptResult {
    SdlsStatus status;                //!< Status returned by decrypt
    bool keyWiped;                    //!< Whether the key buffer was all zeros afterwards
    U8 data[sizeof(KAT_CIPHERTEXT)];  //!< The in-place buffer after the call
};

//! Decrypt the known-answer ciphertext with the given inputs, each defaulting to the valid one
KatDecryptResult decryptKat(const SdlsTcAad& aad,
                            const U8* ciphertext = KAT_CIPHERTEXT,
                            const U8* mac = KAT_MAC,
                            FwSizeType keyLen = AesGcmCipher::KEY_LEN) {
    AesGcmCipher cipher(AesGcmCipher::Direction::DECRYPT);
    SdlsKeyBuffer key = loadKey(KAT_KEY, keyLen);
    KatDecryptResult result = {SdlsStatus::SUCCESS, false, {}};
    (void)::memcpy(result.data, ciphertext, sizeof(result.data));
    result.status =
        cipher.decrypt(key, Fw::ConstByteArray(KAT_IV, AesGcmCipher::IV_LEN), aad.asByteArray(),
                       Fw::ByteArray(result.data, sizeof(result.data)), Fw::ConstByteArray(mac, AesGcmCipher::TAG_LEN));
    result.keyWiped = keyIsWiped(key);
    return result;
}

}  // namespace

// ----------------------------------------------------------------------
// Constants
// ----------------------------------------------------------------------

TEST(AesGcmCipher, ConstantsMatchAes256Gcm) {
    // Copies, since gtest binds its arguments by reference (C++14 ODR-use of static constexpr)
    const FwSizeType keyLen = AesGcmCipher::KEY_LEN;
    const FwSizeType ivLen = AesGcmCipher::IV_LEN;
    const FwSizeType tagLen = AesGcmCipher::TAG_LEN;
    const FwSizeType tcIvSize = SdlsTcAad::IV_SIZE;
    const FwSizeType tmIvSize = SdlsTmAad::IV_SIZE;
    // AES-256 keys are 256 bits; GCM uses a 96-bit IV and a 128-bit tag
    EXPECT_EQ(keyLen, 32u);
    EXPECT_EQ(ivLen, 12u);
    EXPECT_EQ(tagLen, 16u);
    // The AAD utilities reserve exactly one IV field
    EXPECT_EQ(tcIvSize, ivLen);
    EXPECT_EQ(tmIvSize, ivLen);
}

// ----------------------------------------------------------------------
// Encrypt
// ----------------------------------------------------------------------

TEST(AesGcmCipher, EncryptKnownAnswer) {
    AesGcmCipher cipher(AesGcmCipher::Direction::ENCRYPT);
    SdlsKeyBuffer key = loadKey(KAT_KEY, AesGcmCipher::KEY_LEN);
    const SdlsTcAad aad(KAT_VC_ID, KAT_SPI);
    U8 ciphertext[sizeof(KAT_PLAINTEXT)] = {};
    U8 tag[AesGcmCipher::TAG_LEN] = {};

    ASSERT_EQ(cipher.encrypt(key, Fw::ConstByteArray(KAT_IV, AesGcmCipher::IV_LEN), aad.asByteArray(),
                             Fw::ConstByteArray(KAT_PLAINTEXT, sizeof(KAT_PLAINTEXT)),
                             Fw::ByteArray(ciphertext, sizeof(ciphertext)), Fw::ByteArray(tag, sizeof(tag))),
              SdlsStatus::SUCCESS);
    EXPECT_EQ(::memcmp(ciphertext, KAT_CIPHERTEXT, sizeof(KAT_CIPHERTEXT)), 0);
    EXPECT_EQ(::memcmp(tag, KAT_MAC, sizeof(KAT_MAC)), 0);
    // The key schedule lives in the cipher; the caller's copy is wiped
    EXPECT_TRUE(keyIsWiped(key));
}

TEST(AesGcmCipher, EncryptPublishedVector) {
    AesGcmCipher cipher(AesGcmCipher::Direction::ENCRYPT);
    SdlsKeyBuffer key = loadKey(GCM16_KEY, AesGcmCipher::KEY_LEN);
    U8 ciphertext[sizeof(GCM16_PLAINTEXT)] = {};
    U8 tag[AesGcmCipher::TAG_LEN] = {};

    ASSERT_EQ(cipher.encrypt(key, Fw::ConstByteArray(GCM16_IV, AesGcmCipher::IV_LEN),
                             Fw::ConstByteArray(GCM16_AAD, sizeof(GCM16_AAD)),
                             Fw::ConstByteArray(GCM16_PLAINTEXT, sizeof(GCM16_PLAINTEXT)),
                             Fw::ByteArray(ciphertext, sizeof(ciphertext)), Fw::ByteArray(tag, sizeof(tag))),
              SdlsStatus::SUCCESS);
    EXPECT_EQ(::memcmp(ciphertext, GCM16_CIPHERTEXT, sizeof(GCM16_CIPHERTEXT)), 0);
    EXPECT_EQ(::memcmp(tag, GCM16_TAG, sizeof(GCM16_TAG)), 0);
}

TEST(AesGcmCipher, EncryptEmptyPlaintext) {
    AesGcmCipher cipher(AesGcmCipher::Direction::ENCRYPT);
    SdlsKeyBuffer key = loadKey(KAT_KEY, AesGcmCipher::KEY_LEN);
    const SdlsTmAad aad(KAT_VC_ID, KAT_SPI);
    U8 tag[AesGcmCipher::TAG_LEN] = {};

    // GCM over nothing is a pure MAC of the AAD; the tag is still produced
    ASSERT_EQ(
        cipher.encrypt(key, Fw::ConstByteArray(KAT_IV, AesGcmCipher::IV_LEN), aad.asByteArray(),
                       Fw::ConstByteArray(nullptr, 0), Fw::ByteArray(nullptr, 0), Fw::ByteArray(tag, sizeof(tag))),
        SdlsStatus::SUCCESS);

    // The decrypting side accepts that tag over the same AAD and nothing else
    AesGcmCipher decryptor(AesGcmCipher::Direction::DECRYPT);
    key = loadKey(KAT_KEY, AesGcmCipher::KEY_LEN);
    EXPECT_EQ(decryptor.decrypt(key, Fw::ConstByteArray(KAT_IV, AesGcmCipher::IV_LEN), aad.asByteArray(),
                                Fw::ByteArray(nullptr, 0), Fw::ConstByteArray(tag, sizeof(tag))),
              SdlsStatus::SUCCESS);
    const SdlsTmAad otherAad(static_cast<U8>(KAT_VC_ID + 1), KAT_SPI);
    key = loadKey(KAT_KEY, AesGcmCipher::KEY_LEN);
    EXPECT_EQ(decryptor.decrypt(key, Fw::ConstByteArray(KAT_IV, AesGcmCipher::IV_LEN), otherAad.asByteArray(),
                                Fw::ByteArray(nullptr, 0), Fw::ConstByteArray(tag, sizeof(tag))),
              SdlsStatus::MAC_VERIFICATION_FAILURE);
}

TEST(AesGcmCipher, EncryptRejectsWrongKeyLength) {
    AesGcmCipher cipher(AesGcmCipher::Direction::ENCRYPT);
    const SdlsTcAad aad(KAT_VC_ID, KAT_SPI);
    // One byte either side of an AES-256 key, and the AES-128 size that would silently be wrong
    const FwSizeType keyLens[] = {0, 16, AesGcmCipher::KEY_LEN - 1};
    for (const FwSizeType keyLen : keyLens) {
        SdlsKeyBuffer key = loadKey(KAT_KEY, keyLen);
        U8 ciphertext[sizeof(KAT_PLAINTEXT)] = {};
        U8 tag[AesGcmCipher::TAG_LEN] = {};
        const U8 zeros[sizeof(KAT_PLAINTEXT)] = {};

        EXPECT_EQ(cipher.encrypt(key, Fw::ConstByteArray(KAT_IV, AesGcmCipher::IV_LEN), aad.asByteArray(),
                                 Fw::ConstByteArray(KAT_PLAINTEXT, sizeof(KAT_PLAINTEXT)),
                                 Fw::ByteArray(ciphertext, sizeof(ciphertext)), Fw::ByteArray(tag, sizeof(tag))),
                  SdlsStatus::KEY_ERROR)
            << "key length " << keyLen;
        // Wiped even on the failure path, and nothing was written
        EXPECT_TRUE(keyIsWiped(key));
        EXPECT_EQ(::memcmp(ciphertext, zeros, sizeof(ciphertext)), 0);
        EXPECT_EQ(::memcmp(tag, zeros, sizeof(tag)), 0);
    }
}

TEST(AesGcmCipher, EncryptRejectsOversizedPayload) {
    AesGcmCipher cipher(AesGcmCipher::Direction::ENCRYPT);
    SdlsKeyBuffer key = loadKey(KAT_KEY, AesGcmCipher::KEY_LEN);
    const SdlsTcAad aad(KAT_VC_ID, KAT_SPI);
    U8 storage[1] = {};
    U8 tag[AesGcmCipher::TAG_LEN] = {};
    // One past what OpenSSL can take as an int; rejected before a byte is read
    const FwSizeType tooLong = AesGcmCipher::MAX_DATA_LEN + 1;

    EXPECT_EQ(cipher.encrypt(key, Fw::ConstByteArray(KAT_IV, AesGcmCipher::IV_LEN), aad.asByteArray(),
                             Fw::ConstByteArray(storage, tooLong), Fw::ByteArray(storage, tooLong),
                             Fw::ByteArray(tag, sizeof(tag))),
              SdlsStatus::ENCRYPTION_FAILURE);
    EXPECT_TRUE(keyIsWiped(key));
    EXPECT_EQ(storage[0], 0);

    // The same bound on the AAD
    key = loadKey(KAT_KEY, AesGcmCipher::KEY_LEN);
    EXPECT_EQ(cipher.encrypt(key, Fw::ConstByteArray(KAT_IV, AesGcmCipher::IV_LEN),
                             Fw::ConstByteArray(storage, tooLong), Fw::ConstByteArray(storage, sizeof(storage)),
                             Fw::ByteArray(storage, sizeof(storage)), Fw::ByteArray(tag, sizeof(tag))),
              SdlsStatus::ENCRYPTION_FAILURE);
    EXPECT_TRUE(keyIsWiped(key));
}

// ----------------------------------------------------------------------
// Decrypt
// ----------------------------------------------------------------------

TEST(AesGcmCipher, DecryptKnownAnswer) {
    const KatDecryptResult result = decryptKat(SdlsTcAad(KAT_VC_ID, KAT_SPI));
    ASSERT_EQ(result.status, SdlsStatus::SUCCESS);
    // Decrypted in place
    EXPECT_EQ(::memcmp(result.data, KAT_PLAINTEXT, sizeof(KAT_PLAINTEXT)), 0);
    EXPECT_TRUE(result.keyWiped);
}

TEST(AesGcmCipher, DecryptPublishedVector) {
    AesGcmCipher cipher(AesGcmCipher::Direction::DECRYPT);
    SdlsKeyBuffer key = loadKey(GCM16_KEY, AesGcmCipher::KEY_LEN);
    U8 data[sizeof(GCM16_CIPHERTEXT)];
    (void)::memcpy(data, GCM16_CIPHERTEXT, sizeof(data));

    ASSERT_EQ(cipher.decrypt(key, Fw::ConstByteArray(GCM16_IV, AesGcmCipher::IV_LEN),
                             Fw::ConstByteArray(GCM16_AAD, sizeof(GCM16_AAD)), Fw::ByteArray(data, sizeof(data)),
                             Fw::ConstByteArray(GCM16_TAG, AesGcmCipher::TAG_LEN)),
              SdlsStatus::SUCCESS);
    EXPECT_EQ(::memcmp(data, GCM16_PLAINTEXT, sizeof(GCM16_PLAINTEXT)), 0);
}

TEST(AesGcmCipher, DecryptRejectsTamperedMac) {
    // Every single-bit error in the first and last MAC byte
    for (const FwSizeType index : {FwSizeType{0}, AesGcmCipher::TAG_LEN - 1}) {
        for (U8 bit = 0; bit < 8; bit++) {
            U8 mac[AesGcmCipher::TAG_LEN];
            (void)::memcpy(mac, KAT_MAC, sizeof(mac));
            mac[index] = static_cast<U8>(mac[index] ^ (1U << bit));
            const KatDecryptResult result = decryptKat(SdlsTcAad(KAT_VC_ID, KAT_SPI), KAT_CIPHERTEXT, mac);
            EXPECT_EQ(result.status, SdlsStatus::MAC_VERIFICATION_FAILURE) << "byte " << index << " bit " << +bit;
            EXPECT_TRUE(result.keyWiped);
        }
    }
}

TEST(AesGcmCipher, DecryptRejectsTamperedCiphertext) {
    U8 ciphertext[sizeof(KAT_CIPHERTEXT)];
    (void)::memcpy(ciphertext, KAT_CIPHERTEXT, sizeof(ciphertext));
    ciphertext[sizeof(ciphertext) - 1] ^= 0x80;
    const KatDecryptResult result = decryptKat(SdlsTcAad(KAT_VC_ID, KAT_SPI), ciphertext);
    EXPECT_EQ(result.status, SdlsStatus::MAC_VERIFICATION_FAILURE);
    EXPECT_TRUE(result.keyWiped);
}

TEST(AesGcmCipher, DecryptRejectsWrongAad) {
    // Same frame presented on a different virtual channel, then on a different SA
    EXPECT_EQ(decryptKat(SdlsTcAad(static_cast<U8>(KAT_VC_ID + 1), KAT_SPI)).status,
              SdlsStatus::MAC_VERIFICATION_FAILURE);
    EXPECT_EQ(decryptKat(SdlsTcAad(KAT_VC_ID, static_cast<U16>(KAT_SPI + 1))).status,
              SdlsStatus::MAC_VERIFICATION_FAILURE);
}

TEST(AesGcmCipher, DecryptRejectsWrongKeyLength) {
    const FwSizeType keyLens[] = {0, 16, AesGcmCipher::KEY_LEN - 1};
    for (const FwSizeType keyLen : keyLens) {
        const KatDecryptResult result = decryptKat(SdlsTcAad(KAT_VC_ID, KAT_SPI), KAT_CIPHERTEXT, KAT_MAC, keyLen);
        EXPECT_EQ(result.status, SdlsStatus::KEY_ERROR) << "key length " << keyLen;
        EXPECT_TRUE(result.keyWiped);
        // The cipher was never keyed, so the frame is untouched
        EXPECT_EQ(::memcmp(result.data, KAT_CIPHERTEXT, sizeof(KAT_CIPHERTEXT)), 0);
    }
}

TEST(AesGcmCipher, DecryptRejectsOversizedPayload) {
    AesGcmCipher cipher(AesGcmCipher::Direction::DECRYPT);
    SdlsKeyBuffer key = loadKey(KAT_KEY, AesGcmCipher::KEY_LEN);
    const SdlsTcAad aad(KAT_VC_ID, KAT_SPI);
    U8 storage[1] = {0xA5};

    EXPECT_EQ(cipher.decrypt(key, Fw::ConstByteArray(KAT_IV, AesGcmCipher::IV_LEN), aad.asByteArray(),
                             Fw::ByteArray(storage, AesGcmCipher::MAX_DATA_LEN + 1),
                             Fw::ConstByteArray(KAT_MAC, AesGcmCipher::TAG_LEN)),
              SdlsStatus::DECRYPTION_FAILURE);
    EXPECT_TRUE(keyIsWiped(key));
    EXPECT_EQ(storage[0], 0xA5);
}

// ----------------------------------------------------------------------
// Round trip and reuse
// ----------------------------------------------------------------------

TEST(AesGcmCipher, RoundTripAcrossReusedContexts) {
    AesGcmCipher encryptor(AesGcmCipher::Direction::ENCRYPT);
    AesGcmCipher decryptor(AesGcmCipher::Direction::DECRYPT);
    const SdlsTmAad aad(KAT_VC_ID, KAT_SPI);

    // Several frames through the same two contexts, each re-keyed
    for (U8 round = 0; round < 3; round++) {
        U8 iv[AesGcmCipher::IV_LEN];
        (void)::memcpy(iv, KAT_IV, sizeof(iv));
        iv[AesGcmCipher::IV_LEN - 1] = round;
        U8 plaintext[40];
        for (FwSizeType i = 0; i < sizeof(plaintext); i++) {
            plaintext[i] = static_cast<U8>(i + round);
        }
        U8 ciphertext[sizeof(plaintext)] = {};
        U8 tag[AesGcmCipher::TAG_LEN] = {};

        SdlsKeyBuffer key = loadKey(KAT_KEY, AesGcmCipher::KEY_LEN);
        ASSERT_EQ(encryptor.encrypt(key, Fw::ConstByteArray(iv, sizeof(iv)), aad.asByteArray(),
                                    Fw::ConstByteArray(plaintext, sizeof(plaintext)),
                                    Fw::ByteArray(ciphertext, sizeof(ciphertext)), Fw::ByteArray(tag, sizeof(tag))),
                  SdlsStatus::SUCCESS);
        EXPECT_NE(::memcmp(ciphertext, plaintext, sizeof(plaintext)), 0);

        key = loadKey(KAT_KEY, AesGcmCipher::KEY_LEN);
        ASSERT_EQ(
            decryptor.decrypt(key, Fw::ConstByteArray(iv, sizeof(iv)), aad.asByteArray(),
                              Fw::ByteArray(ciphertext, sizeof(ciphertext)), Fw::ConstByteArray(tag, sizeof(tag))),
            SdlsStatus::SUCCESS);
        EXPECT_EQ(::memcmp(ciphertext, plaintext, sizeof(plaintext)), 0);
    }
}

TEST(AesGcmCipher, RecoversAfterFailure) {
    // A rejected frame leaves nothing behind in the context that affects the next one
    AesGcmCipher cipher(AesGcmCipher::Direction::DECRYPT);
    const SdlsTcAad aad(KAT_VC_ID, KAT_SPI);
    U8 data[sizeof(KAT_CIPHERTEXT)];
    U8 badMac[AesGcmCipher::TAG_LEN] = {};

    (void)::memcpy(data, KAT_CIPHERTEXT, sizeof(data));
    SdlsKeyBuffer key = loadKey(KAT_KEY, AesGcmCipher::KEY_LEN);
    ASSERT_EQ(cipher.decrypt(key, Fw::ConstByteArray(KAT_IV, AesGcmCipher::IV_LEN), aad.asByteArray(),
                             Fw::ByteArray(data, sizeof(data)), Fw::ConstByteArray(badMac, sizeof(badMac))),
              SdlsStatus::MAC_VERIFICATION_FAILURE);
    key = loadKey(KAT_KEY, 16);
    ASSERT_EQ(cipher.decrypt(key, Fw::ConstByteArray(KAT_IV, AesGcmCipher::IV_LEN), aad.asByteArray(),
                             Fw::ByteArray(data, sizeof(data)), Fw::ConstByteArray(KAT_MAC, AesGcmCipher::TAG_LEN)),
              SdlsStatus::KEY_ERROR);

    (void)::memcpy(data, KAT_CIPHERTEXT, sizeof(data));
    key = loadKey(KAT_KEY, AesGcmCipher::KEY_LEN);
    ASSERT_EQ(cipher.decrypt(key, Fw::ConstByteArray(KAT_IV, AesGcmCipher::IV_LEN), aad.asByteArray(),
                             Fw::ByteArray(data, sizeof(data)), Fw::ConstByteArray(KAT_MAC, AesGcmCipher::TAG_LEN)),
              SdlsStatus::SUCCESS);
    EXPECT_EQ(::memcmp(data, KAT_PLAINTEXT, sizeof(KAT_PLAINTEXT)), 0);
}

// ----------------------------------------------------------------------
// AAD cache
// ----------------------------------------------------------------------

//! An IV whose low 8 bytes hold value, big-endian, and whose top 4 bytes are zero
SdlsIv ivOf(U64 value) {
    SdlsIv iv(static_cast<U8>(0));
    for (FwSizeType i = 0; i < sizeof(U64); i++) {
        iv[SdlsIvSequence::SIZE - 1 - i] = static_cast<U8>((value >> (8 * i)) & 0xFF);
    }
    return iv;
}

TEST(SdlsIvSequence, BytesRoundTrip) {
    U8 bytes[SdlsIvSequence::SIZE];
    for (FwSizeType i = 0; i < sizeof bytes; i++) {
        bytes[i] = static_cast<U8>(0xA0 + i);
    }
    SdlsIv iv(static_cast<U8>(0));
    SdlsIvSequence::fromBytes(iv, bytes);
    for (FwSizeType i = 0; i < sizeof bytes; i++) {
        ASSERT_EQ(iv[i], bytes[i]) << "byte " << i;
    }
    U8 copied[SdlsIvSequence::SIZE] = {};
    SdlsIvSequence::toBytes(iv, copied);
    ASSERT_EQ(::memcmp(copied, bytes, sizeof bytes), 0);
}

TEST(SdlsIvSequence, IncrementCarriesAndWraps) {
    SdlsIv iv = ivOf(0);
    SdlsIvSequence::increment(iv);
    ASSERT_EQ(iv, ivOf(1));

    // The carry runs through every trailing 0xFF byte and stops at the first that is not
    iv = ivOf(0x00FFFFFFFFFFFFFFULL);
    SdlsIvSequence::increment(iv);
    ASSERT_EQ(iv, ivOf(0x0100000000000000ULL));

    // Out of the low 8 bytes into the top 4
    iv = ivOf(0xFFFFFFFFFFFFFFFFULL);
    SdlsIvSequence::increment(iv);
    SdlsIv expected(static_cast<U8>(0));
    expected[3] = 0x01;
    ASSERT_EQ(iv, expected);

    // All ones wraps to zero
    iv = SdlsIv(static_cast<U8>(0xFF));
    SdlsIvSequence::increment(iv);
    ASSERT_EQ(iv, ivOf(0));
}

TEST(SdlsIvSequence, WindowBounds) {
    // (last, last + window]: the reference itself and anything behind it are out
    ASSERT_FALSE(SdlsIvSequence::isInWindow(ivOf(100), ivOf(100), 10));
    ASSERT_FALSE(SdlsIvSequence::isInWindow(ivOf(100), ivOf(99), 10));
    ASSERT_TRUE(SdlsIvSequence::isInWindow(ivOf(100), ivOf(101), 10));
    ASSERT_TRUE(SdlsIvSequence::isInWindow(ivOf(100), ivOf(110), 10));
    ASSERT_FALSE(SdlsIvSequence::isInWindow(ivOf(100), ivOf(111), 10));
    ASSERT_TRUE(SdlsIvSequence::isInWindow(ivOf(100), ivOf(101), 1));
    ASSERT_FALSE(SdlsIvSequence::isInWindow(ivOf(100), ivOf(102), 1));

    // Every byte of the low 32 bits of the distance is compared, not just the last
    ASSERT_FALSE(SdlsIvSequence::isInWindow(ivOf(100), ivOf(100 + 0x100 + 5), 10));
    ASSERT_FALSE(SdlsIvSequence::isInWindow(ivOf(100), ivOf(100 + 0x10000 + 5), 10));
    ASSERT_FALSE(SdlsIvSequence::isInWindow(ivOf(100), ivOf(100 + 0x1000000 + 5), 10));
    ASSERT_TRUE(SdlsIvSequence::isInWindow(ivOf(100), ivOf(100 + 300), 300));
    ASSERT_FALSE(SdlsIvSequence::isInWindow(ivOf(100), ivOf(100 + 301), 300));
    ASSERT_TRUE(SdlsIvSequence::isInWindow(ivOf(100), ivOf(100 + 0x10000), 0x10000));
    ASSERT_FALSE(SdlsIvSequence::isInWindow(ivOf(100), ivOf(100 + 0x10001), 0x10000));

    // The subtraction borrows across bytes
    ASSERT_TRUE(SdlsIvSequence::isInWindow(ivOf(0xFF), ivOf(0x100), 10));
    ASSERT_TRUE(SdlsIvSequence::isInWindow(ivOf(0xFFFFFFFFFFULL), ivOf(0x10000000005ULL), 10));

    // The largest window reaches 2^32 - 1 and no farther
    ASSERT_TRUE(SdlsIvSequence::isInWindow(ivOf(1), ivOf(0x100000000ULL), 0xFFFFFFFFU));
    ASSERT_FALSE(SdlsIvSequence::isInWindow(ivOf(1), ivOf(0x100000001ULL), 0xFFFFFFFFU));
    ASSERT_FALSE(SdlsIvSequence::isInWindow(ivOf(1), ivOf(0x100000002ULL), 0xFFFFFFFFU));
}

TEST(SdlsIvSequence, WindowRejectsDistanceAboveLowBits) {
    // The low 32 bits of each distance are 5, inside the window; one higher byte is not zero
    for (FwSizeType byte = 0; byte < SdlsIvSequence::SIZE - sizeof(U32); byte++) {
        SdlsIv received = ivOf(6);
        received[byte] = 0x01;
        ASSERT_FALSE(SdlsIvSequence::isInWindow(ivOf(1), received, 10)) << "byte " << byte;
    }
}

TEST(SdlsIvSequence, WindowWrapsModulo) {
    const SdlsIv allOnes(static_cast<U8>(0xFF));
    ASSERT_TRUE(SdlsIvSequence::isInWindow(allOnes, ivOf(0), 10));
    ASSERT_TRUE(SdlsIvSequence::isInWindow(allOnes, ivOf(9), 10));
    ASSERT_FALSE(SdlsIvSequence::isInWindow(allOnes, ivOf(10), 10));
    // One behind across the wrap is a distance of 2^96 - 1
    ASSERT_FALSE(SdlsIvSequence::isInWindow(ivOf(0), allOnes, 0xFFFFFFFFU));
}

TEST(SdlsAadCache, ContentsFollowVcAndSa) {
    Svc::Ccsds::Utils::SdlsAadCache<SdlsTcAad> cache;

    // The pair the cache is constructed holding
    EXPECT_EQ(::memcmp(cache.get(0, 0).bytes, SdlsTcAad(0, 0).bytes, SdlsTcAad::SIZE), 0);

    const SdlsTcAad& first = cache.get(KAT_VC_ID, KAT_SPI);
    EXPECT_EQ(::memcmp(first.bytes, SdlsTcAad(KAT_VC_ID, KAT_SPI).bytes, SdlsTcAad::SIZE), 0);

    // Same pair yields the same contents
    const SdlsTcAad& again = cache.get(KAT_VC_ID, KAT_SPI);
    EXPECT_EQ(::memcmp(again.bytes, SdlsTcAad(KAT_VC_ID, KAT_SPI).bytes, SdlsTcAad::SIZE), 0);

    // A new VC, a new SA, and a return to the first pair each yield that pair's contents
    const SdlsTcAad& newVc = cache.get(static_cast<U8>(KAT_VC_ID + 1), KAT_SPI);
    EXPECT_EQ(::memcmp(newVc.bytes, SdlsTcAad(static_cast<U8>(KAT_VC_ID + 1), KAT_SPI).bytes, SdlsTcAad::SIZE), 0);
    const SdlsTcAad& newSa = cache.get(static_cast<U8>(KAT_VC_ID + 1), static_cast<U16>(KAT_SPI + 1));
    EXPECT_EQ(::memcmp(newSa.bytes, SdlsTcAad(static_cast<U8>(KAT_VC_ID + 1), static_cast<U16>(KAT_SPI + 1)).bytes,
                       SdlsTcAad::SIZE),
              0);
    const SdlsTcAad& back = cache.get(KAT_VC_ID, KAT_SPI);
    EXPECT_EQ(::memcmp(back.bytes, SdlsTcAad(KAT_VC_ID, KAT_SPI).bytes, SdlsTcAad::SIZE), 0);
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
