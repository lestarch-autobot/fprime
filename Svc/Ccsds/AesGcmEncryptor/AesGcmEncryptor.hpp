// ======================================================================
// \title  AesGcmEncryptor.hpp
// \author cadena and claradavisb
// \brief  hpp file for AesGcmEncryptor component implementation class
// ======================================================================

#ifndef Svc_Ccsds_AesGcmEncryptor_HPP
#define Svc_Ccsds_AesGcmEncryptor_HPP

#include "Svc/Ccsds/AesGcmEncryptor/AesGcmEncryptorComponentAc.hpp"
#include "Svc/Ccsds/Types/FppConstantsAc.hpp"
#include "Svc/Ccsds/Types/SdlsIvArrayAc.hpp"
#include "Svc/Ccsds/Types/TMHeaderSerializableAc.hpp"
#include "Svc/Ccsds/Types/TMTrailerSerializableAc.hpp"
#include "Svc/Ccsds/Utils/AesGcm/AesGcmCipher.hpp"
#include "Svc/Ccsds/Utils/SdlsAad.hpp"

namespace Svc {

namespace Ccsds {

class AesGcmEncryptor final : public AesGcmEncryptorComponentBase {
    //! If  m_outBuf is available, or still in flight downstream
    enum class BufferOwnershipState {
        NOT_OWNED,  //!< m_outBuf has been emitted and not yet returned
        OWNED,      //!< m_outBuf is free for the next frame
    };

  public:
    //! Largest output frame the downstream chain carries: the TM data field less the 2-byte SA index
    static constexpr FwSizeType MAX_OUTPUT_SIZE =
        ComCfg::TmFrameFixedSize - TMHeader::SERIALIZED_SIZE - TMTrailer::SERIALIZED_SIZE - sizeof(U16);

    // ----------------------------------------------------------------------
    // Component construction and destruction
    // ----------------------------------------------------------------------

    //! Construct AesGcmEncryptor object
    explicit AesGcmEncryptor(const char* const compName  //!< The component name
    );

    //! Destroy AesGcmEncryptor object
    ~AesGcmEncryptor();

    AesGcmEncryptor(const AesGcmEncryptor&) = delete;
    AesGcmEncryptor& operator=(const AesGcmEncryptor&) = delete;
    AesGcmEncryptor(AesGcmEncryptor&&) = delete;
    AesGcmEncryptor& operator=(AesGcmEncryptor&&) = delete;

    // ----------------------------------------------------------------------
    // Public methods
    // ----------------------------------------------------------------------

    //! Set the IV the next frame is encrypted under; later frames count up from it, wrapping at
    //! 2^96. Without this call the sequence starts from a random 96-bit value drawn when the
    //! first frame is encrypted, so a key that outlives a restart is not reused with the same
    //! IVs. A project that needs a sequence continuous across restarts restores it here from
    //! non-volatile state, and is then responsible for never presenting an IV twice under one
    //! key. Safe to call while frames are flowing.
    void setNextIv(const SdlsIv& iv  //!< IV for the next frame
    );

    //! Get the IV the next frame will be encrypted under, for a project to persist across restarts.
    //! \return true if iv was set; false if the sequence has not been seeded yet
    bool getNextIv(SdlsIv& iv  //!< Receives the next IV
    );

  private:
    // ----------------------------------------------------------------------
    // Handler implementations for typed input ports
    // ----------------------------------------------------------------------

    //! Handler implementation for encryptIn
    //!
    //! Port to receive the security association index and iv/data buffer to encrypt
    void encryptIn_handler(FwIndexType portNum,  //!< The port number
                           U16 securityAssociationIndex,
                           Fw::Buffer& data,
                           const ComCfg::FrameContext& context) override;

    //! Handler implementation for encryptReturnIn
    //!
    //! Port for receiving back ownership of buffers sent on encryptOut
    void encryptReturnIn_handler(FwIndexType portNum,  //!< The port number
                                 Fw::Buffer& data,
                                 const ComCfg::FrameContext& context) override;

    // ----------------------------------------------------------------------
    // Helpers
    // ----------------------------------------------------------------------

    //! Report a failed frame, passing the incoming buffer out with the status
    void failFrame(Fw::Buffer& data, const ComCfg::FrameContext& context, Svc::Ccsds::SdlsStatus status);

  private:
    // ----------------------------------------------------------------------
    // Member variables
    // ----------------------------------------------------------------------

    //! Storage for the assembled IV | ciphertext | MAC output, sized by
    //! ComCfg.TmFrameFixedSize
    U8 m_outBuf[ComCfg::TmFrameFixedSize];

    //! If  m_outBuf is free for the next frame
    BufferOwnershipState m_bufferState;

    //! AES-256-GCM cipher, built once at construction and re-keyed per frame
    Svc::Ccsds::Utils::AesGcmCipher m_cipher;

    //! AAD for the most recent VC and SA
    Svc::Ccsds::Utils::SdlsAadCache<Svc::Ccsds::Utils::SdlsTmAad> m_aad;

    //! Whether m_nextIv holds a sequence position; false until setNextIv() or the first frame
    bool m_nextIvValid;

    //! IV the next frame is encrypted under, incremented per frame
    SdlsIv m_nextIv;
};

}  // namespace Ccsds

}  // namespace Svc

#endif
