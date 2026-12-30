// ======================================================================
// \title  AesGcmDecryptor.cpp
// \author cadena and claradavisb
// \brief  cpp file for AesGcmDecryptor component implementation class
// ======================================================================

#include "Svc/Ccsds/AesGcmDecryptor/AesGcmDecryptor.hpp"

#include <openssl/crypto.h>

#include "Svc/Ccsds/Utils/SdlsIvSequence.hpp"

namespace Svc {

namespace Ccsds {

static_assert(Utils::AesGcmCipher::IV_LEN == Utils::SdlsIvSequence::SIZE, "SdlsIv must be the width of a GCM IV");

// ----------------------------------------------------------------------
// Component construction and destruction
// ----------------------------------------------------------------------

AesGcmDecryptor ::AesGcmDecryptor(const char* const compName)
    : AesGcmDecryptorComponentBase(compName),
      m_cipher(Utils::AesGcmCipher::Direction::DECRYPT),
      m_aad(),
      m_antiReplayEnabled(false),
      m_antiReplayWindow(DEFAULT_ANTI_REPLAY_WINDOW),
      m_lastAcceptedIvValid(false),
      m_lastAcceptedIv(static_cast<U8>(0)) {}

AesGcmDecryptor ::~AesGcmDecryptor() {}

// ----------------------------------------------------------------------
// Public methods
// ----------------------------------------------------------------------

void AesGcmDecryptor ::configureAntiReplay(bool enabled, U32 window) {
    FW_ASSERT(window > 0);
    // decryptIn is guarded; taking the same lock keeps a frame from seeing half an update
    this->lock();
    this->m_antiReplayEnabled = enabled;
    this->m_antiReplayWindow = window;
    this->unLock();
}

void AesGcmDecryptor ::setLastAcceptedIv(const SdlsIv& iv) {
    this->lock();
    this->m_lastAcceptedIv = iv;
    this->m_lastAcceptedIvValid = true;
    this->unLock();
}

bool AesGcmDecryptor ::getLastAcceptedIv(SdlsIv& iv) {
    this->lock();
    const bool valid = this->m_lastAcceptedIvValid;
    if (valid) {
        iv = this->m_lastAcceptedIv;
    }
    this->unLock();
    return valid;
}

// ----------------------------------------------------------------------
// Handler implementations for typed input ports
// ----------------------------------------------------------------------

void AesGcmDecryptor ::decryptIn_handler(FwIndexType portNum,
                                         U16 securityAssociationIndex,
                                         Fw::Buffer& data,
                                         const ComCfg::FrameContext& context) {
    // Layout after CcsdsSdlsDeframer strips the SPI: IV (12) | ciphertext (N) | MAC (16).

    if (data.getSize() < Utils::AesGcmCipher::IV_LEN + Utils::AesGcmCipher::TAG_LEN) {
        // Too short to hold an IV and a MAC
        this->decryptOut_out(0, Svc::Ccsds::SdlsStatus::DECRYPTION_FAILURE, data, context);
        return;
    }

    Svc::Ccsds::SdlsKeyBuffer key;
    const Svc::Ccsds::SdlsStatus keyStatus = this->keyGet_out(0, securityAssociationIndex, key);
    if (keyStatus != Svc::Ccsds::SdlsStatus::SUCCESS) {
        // The key manager may have written key bytes before failing; leave none on the stack
        OPENSSL_cleanse(key.getBuffAddr(), key.getCapacity());
        this->decryptOut_out(0, Svc::Ccsds::SdlsStatus::KEY_ERROR, data, context);
        return;
    }

    const FwSizeType cipherLen =
        static_cast<FwSizeType>(data.getSize()) - Utils::AesGcmCipher::IV_LEN - Utils::AesGcmCipher::TAG_LEN;
    const Fw::ConstByteArray iv(data.getData(), Utils::AesGcmCipher::IV_LEN);
    const Fw::ByteArray ciphertext(data.getData() + Utils::AesGcmCipher::IV_LEN, cipherLen);
    const Fw::ConstByteArray tag(ciphertext.bytes + cipherLen, Utils::AesGcmCipher::TAG_LEN);

    // Authenticated but not encrypted; the VC travels in the context. The cipher wipes the key on
    // every path and reports a key that is not AES-256 sized as KEY_ERROR
    const Utils::SdlsTcAad& aad = this->m_aad.get(context.get_vcId(), securityAssociationIndex);
    const Svc::Ccsds::SdlsStatus status = this->m_cipher.decrypt(key, iv, aad.asByteArray(), ciphertext, tag);
    if (status != Svc::Ccsds::SdlsStatus::SUCCESS) {
        this->decryptOut_out(0, status, data, context);
        return;
    }

    // Only an authenticated IV may move the window, so a forged frame cannot desynchronize it.
    // With no reference yet, the first authenticated frame is accepted and becomes it
    SdlsIv receivedIv;
    Utils::SdlsIvSequence::fromBytes(receivedIv, iv.bytes);
    if (this->m_antiReplayEnabled && this->m_lastAcceptedIvValid &&
        !Utils::SdlsIvSequence::isInWindow(this->m_lastAcceptedIv, receivedIv, this->m_antiReplayWindow)) {
        // The buffer holds authentic plaintext of a replayed frame; it goes back unadvanced with
        // a failure status, which the client must drop
        this->log_WARNING_HI_IvReplayed(securityAssociationIndex, receivedIv, this->m_lastAcceptedIv);
        this->decryptOut_out(0, Svc::Ccsds::SdlsStatus::ANTI_REPLAY_FAILURE, data, context);
        return;
    }
    this->m_lastAcceptedIv = receivedIv;
    this->m_lastAcceptedIvValid = true;

    // Move to the plaintext, decrypted in place over the ciphertext
    data.advance(static_cast<FwSignedSizeType>(Utils::AesGcmCipher::IV_LEN));
    data.setSize(static_cast<Fw::Buffer::SizeType>(cipherLen));
    this->decryptOut_out(0, Svc::Ccsds::SdlsStatus::SUCCESS, data, context);
}

void AesGcmDecryptor ::decryptReturnIn_handler(FwIndexType portNum,
                                               Fw::Buffer& data,
                                               const ComCfg::FrameContext& context) {
    this->bufferReturnOut_out(0, data, context);
}

}  // namespace Ccsds

}  // namespace Svc
