// ======================================================================
// \title  ComponentStoreTester.cpp
// \brief  Test component: two clients of a Svc.ComponentStore, driven by command
// ======================================================================

#include "Ref/ComponentStoreTester/ComponentStoreTester.hpp"

namespace Ref {

namespace {

//! Number of the first `size` bytes that differ from the pattern of a seed
FwSizeType countMismatches(const Fw::Buffer& data, U32 seed) {
    const U8* const bytes = data.getData();
    FwSizeType mismatches = 0;
    for (FwSizeType i = 0; i < data.getSize(); i++) {
        if (bytes[i] != ComponentStoreTester::patternByte(seed, i)) {
            mismatches++;
        }
    }
    return mismatches;
}

}  // namespace

// ----------------------------------------------------------------------
// Data pattern and requests
// ----------------------------------------------------------------------

ComponentStoreTester::ComponentStoreTester(const char* const compName)
    : ComponentStoreTesterComponentBase(compName), m_stores(), m_loads(), m_alternate() {}

U8 ComponentStoreTester::patternByte(U32 seed, FwSizeType index) {
    constexpr U32 INDEX_MULTIPLIER = 0x9E3779B9U;
    constexpr U32 ZERO_REPLACEMENT = 0xFFFFFFFFU;  // xorshift32 maps zero to zero
    U32 x = seed ^ ((static_cast<U32>(index) + 1U) * INDEX_MULTIPLIER);
    if (x == 0U) {
        x = ZERO_REPLACEMENT;
    }
    x ^= x << 13U;
    x ^= x >> 17U;
    x ^= x << 5U;
    return static_cast<U8>(x & 0xFFU);
}

FwSizeType ComponentStoreTester::Pool::countFree() const {
    FwSizeType count = 0;
    for (const Request& request : this->requests) {
        if (request.purpose == Purpose::FREE) {
            count++;
        }
    }
    return count;
}

ComponentStoreTester::Request& ComponentStoreTester::Pool::take(Purpose purpose,
                                                                U16 client,
                                                                U16 recordNumber,
                                                                U32 typeTag,
                                                                FwSizeType capacity,
                                                                U32 seedA,
                                                                U32 seedB) {
    FW_ASSERT(purpose != Purpose::FREE);
    FW_ASSERT(capacity <= BUFFER_SIZE, static_cast<FwAssertArgType>(capacity));
    FwSizeType index = 0;
    while ((index < SIZE) && (this->requests[index].purpose != Purpose::FREE)) {
        index++;
    }
    FW_ASSERT(index < SIZE);  // admit checked that enough requests are free
    Request& request = this->requests[index];
    request.purpose = purpose;
    request.client = client;
    request.recordNumber = recordNumber;
    request.typeTag = typeTag;
    request.seedA = seedA;
    request.seedB = seedB;
    request.capacity = capacity;
    return request;
}

ComponentStoreTester::Request* ComponentStoreTester::Pool::match(FwIndexType client,
                                                                 U16 recordNumber,
                                                                 const Fw::Buffer& data) {
    for (Request& request : this->requests) {
        if ((request.purpose != Purpose::FREE) && (request.client == client) &&
            (request.recordNumber == recordNumber) && (data.getData() == &request.data[0]) &&
            (data.getCapacity() == request.capacity)) {
            return &request;
        }
    }
    return nullptr;
}

Fw::CmdResponse ComponentStoreTester::admit(U16 client, FwSizeType size, FwSizeType stores, FwSizeType loads) const {
    if ((client >= NUM_CLIENTS) || (size > BUFFER_SIZE)) {
        return Fw::CmdResponse::VALIDATION_ERROR;
    }
    if ((this->m_stores.countFree() < stores) || (this->m_loads.countFree() < loads)) {
        return Fw::CmdResponse::BUSY;
    }
    return Fw::CmdResponse::OK;
}

ComponentStoreTester::Request& ComponentStoreTester::prepareStore(Purpose purpose,
                                                                  U16 client,
                                                                  U16 recordNumber,
                                                                  U32 typeTag,
                                                                  FwSizeType size,
                                                                  U32 seed) {
    Request& request = this->m_stores.take(purpose, client, recordNumber, typeTag, size, seed, seed);
    for (FwSizeType i = 0; i < size; i++) {
        request.data[i] = patternByte(seed, i);
    }
    return request;
}

ComponentStoreTester::Request& ComponentStoreTester::prepareLoad(Purpose purpose,
                                                                 U16 client,
                                                                 U16 recordNumber,
                                                                 U32 typeTag,
                                                                 FwSizeType capacity,
                                                                 U32 seedA,
                                                                 U32 seedB) {
    Request& request = this->m_loads.take(purpose, client, recordNumber, typeTag, capacity, seedA, seedB);
    for (FwSizeType i = 0; i < capacity; i++) {
        U8 poison = static_cast<U8>(~patternByte(seedA, i));
        if (poison == patternByte(seedB, i)) {
            poison = static_cast<U8>(poison ^ 1U);  // still differs from both patterns
        }
        request.data[i] = poison;
    }
    return request;
}

void ComponentStoreTester::sendStore(Request& request) {
    Fw::Buffer buffer(&request.data[0], request.capacity);
    this->storeOut_out(static_cast<FwIndexType>(request.client), request.recordNumber, request.typeTag, buffer);
}

void ComponentStoreTester::sendLoad(Request& request) {
    Fw::Buffer buffer(&request.data[0], request.capacity);
    this->loadOut_out(static_cast<FwIndexType>(request.client), request.recordNumber, request.typeTag, buffer);
}

// ----------------------------------------------------------------------
// Task start and completions
// ----------------------------------------------------------------------

void ComponentStoreTester::preamble() {
    this->log_ACTIVITY_HI_Started();
}

void ComponentStoreTester::storeDoneIn_handler(FwIndexType portNum,
                                               U16 recordNumber,
                                               const Svc::ComponentStoreStatus& status,
                                               Fw::Buffer& data) {
    Request* const request = this->m_stores.match(portNum, recordNumber, data);
    if ((request == nullptr) || (data.getSize() != request->capacity)) {
        this->log_WARNING_HI_UnexpectedCompletion(static_cast<U16>(portNum), recordNumber, status);
    } else if (request->purpose == Purpose::ALTERNATE) {
        this->continueAlternate(*request, status);
    } else {
        request->purpose = Purpose::FREE;
        this->log_ACTIVITY_HI_StoreDone(request->client, recordNumber, status, request->seedA);
    }
}

void ComponentStoreTester::loadDoneIn_handler(FwIndexType portNum,
                                              U16 recordNumber,
                                              const Svc::ComponentStoreStatus& status,
                                              Fw::Buffer& data) {
    Request* const request = this->m_loads.match(portNum, recordNumber, data);
    if (request == nullptr) {
        this->log_WARNING_HI_UnexpectedCompletion(static_cast<U16>(portNum), recordNumber, status);
        return;
    }
    const FwSizeType mismatchesA = countMismatches(data, request->seedA);
    if (request->purpose == Purpose::LOAD_EITHER) {
        const FwSizeType mismatchesB = countMismatches(data, request->seedB);
        const bool closerToB = mismatchesB < mismatchesA;
        this->log_ACTIVITY_HI_LoadEitherDone(request->client, recordNumber, status, data.getSize(),
                                             closerToB ? request->seedB : request->seedA,
                                             closerToB ? mismatchesB : mismatchesA);
    } else {
        this->log_ACTIVITY_HI_LoadDone(request->client, recordNumber, status, data.getSize(), request->seedA,
                                       mismatchesA);
    }
    request->purpose = Purpose::FREE;
}

void ComponentStoreTester::continueAlternate(Request& request, const Svc::ComponentStoreStatus& status) {
    Alternate& alternate = this->m_alternate;
    FW_ASSERT(alternate.outstanding > 0);
    alternate.outstanding--;
    alternate.completed++;
    if ((status != Svc::ComponentStoreStatus::OK) && (status != Svc::ComponentStoreStatus::SUPERSEDED) &&
        (alternate.status == Svc::ComponentStoreStatus::OK)) {
        alternate.status = status;
        alternate.toSend = 0;
    }
    if (alternate.toSend > 0) {
        alternate.toSend--;
        alternate.outstanding++;
        this->sendStore(request);
        return;
    }
    request.purpose = Purpose::FREE;
    if (alternate.outstanding == 0) {
        this->log_ACTIVITY_HI_StoreAlternateDone(request.client, request.recordNumber, alternate.status,
                                                 alternate.completed);
    }
}

// ----------------------------------------------------------------------
// Commands
// ----------------------------------------------------------------------

void ComponentStoreTester::STORE_cmdHandler(FwOpcodeType opCode,
                                            U32 cmdSeq,
                                            U16 client,
                                            U16 recordNumber,
                                            U32 typeTag,
                                            FwSizeType size,
                                            U32 seed) {
    const Fw::CmdResponse response = this->admit(client, size, 1, 0);
    if (response == Fw::CmdResponse::OK) {
        this->sendStore(this->prepareStore(Purpose::STORE, client, recordNumber, typeTag, size, seed));
    }
    this->cmdResponse_out(opCode, cmdSeq, response);
}

void ComponentStoreTester::LOAD_cmdHandler(FwOpcodeType opCode,
                                           U32 cmdSeq,
                                           U16 client,
                                           U16 recordNumber,
                                           U32 typeTag,
                                           FwSizeType capacity,
                                           U32 seed) {
    const Fw::CmdResponse response = this->admit(client, capacity, 0, 1);
    if (response == Fw::CmdResponse::OK) {
        this->sendLoad(this->prepareLoad(Purpose::LOAD, client, recordNumber, typeTag, capacity, seed, seed));
    }
    this->cmdResponse_out(opCode, cmdSeq, response);
}

void ComponentStoreTester::STORE_STORE_LOAD_cmdHandler(FwOpcodeType opCode,
                                                       U32 cmdSeq,
                                                       U16 client,
                                                       U16 recordNumber,
                                                       U32 typeTag,
                                                       FwSizeType size,
                                                       U32 seedA,
                                                       U32 seedB) {
    const Fw::CmdResponse response = this->admit(client, size, 2, 1);
    if (response == Fw::CmdResponse::OK) {
        // All data is prepared first, so that the three requests leave back to back
        Request& first = this->prepareStore(Purpose::STORE, client, recordNumber, typeTag, size, seedA);
        Request& second = this->prepareStore(Purpose::STORE, client, recordNumber, typeTag, size, seedB);
        Request& load = this->prepareLoad(Purpose::LOAD, client, recordNumber, typeTag, size, seedB, seedB);
        this->sendStore(first);
        this->sendStore(second);
        this->sendLoad(load);
    }
    this->cmdResponse_out(opCode, cmdSeq, response);
}

void ComponentStoreTester::STORE_ALTERNATE_cmdHandler(FwOpcodeType opCode,
                                                      U32 cmdSeq,
                                                      U16 client,
                                                      U16 recordNumber,
                                                      U32 typeTag,
                                                      FwSizeType size,
                                                      U32 seedA,
                                                      U32 seedB,
                                                      U32 stores) {
    Fw::CmdResponse response = this->admit(client, size, 2, 0);
    if (stores < 2) {
        response = Fw::CmdResponse::VALIDATION_ERROR;
    } else if (this->m_alternate.outstanding > 0) {
        response = Fw::CmdResponse::BUSY;
    }
    if (response == Fw::CmdResponse::OK) {
        Request& first = this->prepareStore(Purpose::ALTERNATE, client, recordNumber, typeTag, size, seedA);
        Request& second = this->prepareStore(Purpose::ALTERNATE, client, recordNumber, typeTag, size, seedB);
        this->m_alternate = Alternate();
        this->m_alternate.toSend = stores - 2;
        this->m_alternate.outstanding = 2;
        this->sendStore(first);
        this->sendStore(second);
    }
    this->cmdResponse_out(opCode, cmdSeq, response);
}

void ComponentStoreTester::LOAD_EITHER_cmdHandler(FwOpcodeType opCode,
                                                  U32 cmdSeq,
                                                  U16 client,
                                                  U16 recordNumber,
                                                  U32 typeTag,
                                                  FwSizeType capacity,
                                                  U32 seedA,
                                                  U32 seedB) {
    const Fw::CmdResponse response = this->admit(client, capacity, 0, 1);
    if (response == Fw::CmdResponse::OK) {
        this->sendLoad(this->prepareLoad(Purpose::LOAD_EITHER, client, recordNumber, typeTag, capacity, seedA, seedB));
    }
    this->cmdResponse_out(opCode, cmdSeq, response);
}

}  // namespace Ref
