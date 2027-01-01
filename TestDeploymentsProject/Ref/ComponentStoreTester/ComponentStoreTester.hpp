// ======================================================================
// \title  ComponentStoreTester.hpp
// \brief  Test component: two clients of a Svc.ComponentStore, driven by command
// ======================================================================

#ifndef Ref_ComponentStoreTester_HPP
#define Ref_ComponentStoreTester_HPP

#include "Ref/ComponentStoreTester/ComponentStoreTesterComponentAc.hpp"
#include "Ref/ComponentStoreTester/FppConstantsAc.hpp"

namespace Ref {

class ComponentStoreTester final : public ComponentStoreTesterComponentBase {
    friend class ComponentStoreTesterTester;

  public:
    static constexpr FwSizeType NUM_CLIENTS = ComponentStoreTester_NUM_CLIENTS;  //!< Number of clients
    static constexpr FwSizeType BUFFER_SIZE = ComponentStoreTester_BUFFER_SIZE;  //!< Size of each request buffer

    //! Construct ComponentStoreTester object
    explicit ComponentStoreTester(const char* const compName  //!< The component name
    );

    //! Destroy ComponentStoreTester object
    ~ComponentStoreTester() = default;

    ComponentStoreTester(const ComponentStoreTester&) = delete;
    ComponentStoreTester& operator=(const ComponentStoreTester&) = delete;

    //! Byte of the data pattern of a seed: low 8 bits of one xorshift32 step from seed ^ ((index + 1) * 0x9E3779B9)
    static U8 patternByte(U32 seed, FwSizeType index);

  private:
    //! What a request belongs to, which decides how its completion is reported
    enum class Purpose : U8 { FREE, STORE, LOAD, LOAD_EITHER, ALTERNATE };

    //! One request buffer and the request it was last sent with
    struct Request {
        Purpose purpose = Purpose::FREE;  //!< FREE while no completion is outstanding
        U16 client = 0;                   //!< Client the request was sent as
        U16 recordNumber = 0;             //!< Record number of the request
        U32 typeTag = 0;                  //!< Type tag of the request
        U32 seedA = 0;                    //!< Seed of the data stored or expected
        U32 seedB = 0;                    //!< Other expected seed of LOAD_EITHER, else equal to seedA
        FwSizeType capacity = 0;          //!< Size the buffer was sent with
        U8 data[BUFFER_SIZE] = {};        //!< Buffer memory
    };

    //! Requests of one direction. Stores and loads use separate memory
    struct Pool {
        static constexpr FwSizeType SIZE = 4;  //!< Requests that can be outstanding at once
        Request requests[SIZE];                //!< The requests

        //! Number of requests that are free
        FwSizeType countFree() const;

        //! Take a free request and fill it in. At least one is free
        Request&
        take(Purpose purpose, U16 client, U16 recordNumber, U32 typeTag, FwSizeType capacity, U32 seedA, U32 seedB);

        //! The outstanding request a completion belongs to, or nullptr
        Request* match(FwIndexType client, U16 recordNumber, const Fw::Buffer& data);
    };

    //! Progress of STORE_ALTERNATE
    struct Alternate {
        U32 toSend = 0;                                                    //!< Stores not yet sent
        U32 outstanding = 0;                                               //!< Stores sent and not completed
        U32 completed = 0;                                                 //!< Stores completed
        Svc::ComponentStoreStatus status = Svc::ComponentStoreStatus::OK;  //!< First failure, or OK
    };

    //! Emits Started on the task of the component
    void preamble() override;

    void storeDoneIn_handler(FwIndexType portNum,
                             U16 recordNumber,
                             const Svc::ComponentStoreStatus& status,
                             Fw::Buffer& data) override;

    void loadDoneIn_handler(FwIndexType portNum,
                            U16 recordNumber,
                            const Svc::ComponentStoreStatus& status,
                            Fw::Buffer& data) override;

    void STORE_cmdHandler(FwOpcodeType opCode,
                          U32 cmdSeq,
                          U16 client,
                          U16 recordNumber,
                          U32 typeTag,
                          FwSizeType size,
                          U32 seed) override;

    void LOAD_cmdHandler(FwOpcodeType opCode,
                         U32 cmdSeq,
                         U16 client,
                         U16 recordNumber,
                         U32 typeTag,
                         FwSizeType capacity,
                         U32 seed) override;

    void STORE_STORE_LOAD_cmdHandler(FwOpcodeType opCode,
                                     U32 cmdSeq,
                                     U16 client,
                                     U16 recordNumber,
                                     U32 typeTag,
                                     FwSizeType size,
                                     U32 seedA,
                                     U32 seedB) override;

    void STORE_ALTERNATE_cmdHandler(FwOpcodeType opCode,
                                    U32 cmdSeq,
                                    U16 client,
                                    U16 recordNumber,
                                    U32 typeTag,
                                    FwSizeType size,
                                    U32 seedA,
                                    U32 seedB,
                                    U32 stores) override;

    void LOAD_EITHER_cmdHandler(FwOpcodeType opCode,
                                U32 cmdSeq,
                                U16 client,
                                U16 recordNumber,
                                U32 typeTag,
                                FwSizeType capacity,
                                U32 seedA,
                                U32 seedB) override;

    //! VALIDATION_ERROR for arguments this component cannot send, BUSY without enough free requests, else OK
    Fw::CmdResponse admit(U16 client, FwSizeType size, FwSizeType stores, FwSizeType loads) const;

    //! Take a store request and fill its buffer with the pattern of the seed
    Request& prepareStore(Purpose purpose, U16 client, U16 recordNumber, U32 typeTag, FwSizeType size, U32 seed);

    //! Take a load request and fill its buffer with bytes that match neither expected pattern
    Request&
    prepareLoad(Purpose purpose, U16 client, U16 recordNumber, U32 typeTag, FwSizeType capacity, U32 seedA, U32 seedB);

    //! Send a prepared store request
    void sendStore(Request& request);

    //! Send a prepared load request
    void sendLoad(Request& request);

    //! Count a completion of STORE_ALTERNATE, send the buffer again while stores remain, and report the end
    void continueAlternate(Request& request, const Svc::ComponentStoreStatus& status);

    Pool m_stores;          //!< Store requests
    Pool m_loads;           //!< Load requests
    Alternate m_alternate;  //!< State of STORE_ALTERNATE, one sequence at a time
};

}  // namespace Ref

#endif
