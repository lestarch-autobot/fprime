// ======================================================================
// \title  AesGcmDecryptor.hpp
// \author cadena and claradavisb
// \brief  hpp file for AesGcmDecryptor component implementation class
// ======================================================================

#ifndef Svc_Ccsds_AesGcmDecryptor_HPP
#define Svc_Ccsds_AesGcmDecryptor_HPP

#include "Svc/Ccsds/AesGcmDecryptor/AesGcmDecryptorComponentAc.hpp"
#include "Svc/Ccsds/Types/SdlsIvArrayAc.hpp"
#include "Svc/Ccsds/Utils/AesGcm/AesGcmCipher.hpp"
#include "Svc/Ccsds/Utils/SdlsAad.hpp"

namespace Svc {

namespace Ccsds {

class AesGcmDecryptor final : public AesGcmDecryptorComponentBase {
  public:
    //! Anti-replay window in effect until configureAntiReplay() is called; matches the ground segment's default
    static constexpr U32 DEFAULT_ANTI_REPLAY_WINDOW = 10;

    // ----------------------------------------------------------------------
    // Component construction and destruction
    // ----------------------------------------------------------------------

    //! Construct AesGcmDecryptor object
    explicit AesGcmDecryptor(const char* const compName  //!< The component name
    );

    //! Destroy AesGcmDecryptor object
    ~AesGcmDecryptor();

    // The component owns an OpenSSL cipher context, it must not be copied or moved
    AesGcmDecryptor(const AesGcmDecryptor&) = delete;
    AesGcmDecryptor& operator=(const AesGcmDecryptor&) = delete;
    AesGcmDecryptor(AesGcmDecryptor&&) = delete;
    AesGcmDecryptor& operator=(AesGcmDecryptor&&) = delete;

    // ----------------------------------------------------------------------
    // Public methods
    // ----------------------------------------------------------------------

    //! Enable or disable anti-replay checking of the IV as a sequence number.
    //!
    //! When enabled, an authenticated frame is accepted only if its IV is one of the next
    //! `window` values after the last accepted IV (modulo 2^96); any other authenticated frame
    //! is dropped with ANTI_REPLAY_FAILURE. Anti-replay is enabled with
    //! DEFAULT_ANTI_REPLAY_WINDOW until this is called; disabling it accepts replayed frames
    //! and is only for a ground segment that does not send sequential IVs. Safe to call while
    //! frames are flowing.
    void configureAntiReplay(bool enabled,  //!< Whether to check the IV against the window
                             U32 window     //!< Number of IVs past the last accepted one to accept; must be > 0
    );

    //! Set the IV the anti-replay window is measured from, e.g. one restored from non-volatile
    //! storage. Until this is called or a frame is accepted there is no reference, and the first
    //! authenticated frame is accepted whatever its IV and becomes the reference. Safe to call
    //! while frames are flowing.
    void setLastAcceptedIv(const SdlsIv& iv  //!< IV to treat as the last one accepted
    );

    //! Get the IV of the last frame accepted, for a project to persist across restarts.
    //! \return true if iv was set; false if no frame has been accepted and none was set
    bool getLastAcceptedIv(SdlsIv& iv  //!< Receives the last accepted IV
    );

  private:
    // ----------------------------------------------------------------------
    // Handler implementations for typed input ports
    // ----------------------------------------------------------------------

    //! Handler implementation for decryptIn
    //!
    //! Port to receive the security association index and iv/data buffer to decrypt
    void decryptIn_handler(FwIndexType portNum,  //!< The port number
                           U16 securityAssociationIndex,
                           Fw::Buffer& data,
                           const ComCfg::FrameContext& context) override;

    //! Handler implementation for decryptReturnIn
    //!
    //! Port for receiving back ownership of buffers sent on decryptOut
    void decryptReturnIn_handler(FwIndexType portNum,  //!< The port number
                                 Fw::Buffer& data,
                                 const ComCfg::FrameContext& context) override;

  private:
    // ----------------------------------------------------------------------
    // Member variables
    // ----------------------------------------------------------------------

    //! AES-256-GCM cipher, built once at construction and re-keyed per frame
    Svc::Ccsds::Utils::AesGcmCipher m_cipher;

    //! AAD for the most recent VC and SA
    Svc::Ccsds::Utils::SdlsAadCache<Svc::Ccsds::Utils::SdlsTcAad> m_aad;

    //! Whether authenticated frames are also checked against the anti-replay window
    bool m_antiReplayEnabled;

    //! Number of IVs past m_lastAcceptedIv that are accepted
    U32 m_antiReplayWindow;

    //! Whether m_lastAcceptedIv holds a reference; false until a frame is accepted or one is set
    bool m_lastAcceptedIvValid;

    //! IV of the last frame accepted, the reference point of the anti-replay window
    SdlsIv m_lastAcceptedIv;
};

}  // namespace Ccsds

}  // namespace Svc

#endif
