// AgentChannel.cpp - the agent port's session/channel manager and packet dispatch.
// Original lines/format strings preserved where they cross the wire or the log.
#include "AgentChannel.h"
#include "../BloodLib/Daemon.h"
#include "../BloodLib/Log.h"
#include <stdlib.h>

SOURCE_FILE("AgentChannel.cpp");

namespace market {

namespace {
AgentChannelMgr* g_manager = NULL;
const wchar_t* const kTag = L"agent channel";
const wchar_t* const kPacketTag = L"agent packet handler";
const wchar_t* const kJobTag = L"job context";
const wchar_t* const kFuncHello = L"HandleMarketReaderHelloReq";
const wchar_t* const kFuncSearch = L"HandleMarketReaderSearchItemReq";
const wchar_t* const kFuncLowest = L"HandleMarketReaderRetrieveInstantSaleItemLowestPriceReq";
// The original's required packet versions (--version prints 11.0 and 10.0).
const u16 kMarketReaderPacketVersion = 11;
const u16 kEconomyCommonPacketVersion = 10;
} // namespace

AgentChannel::AgentChannel(u16 wid) : agentWid(wid) {}

AgentChannelMgr::AgentChannelMgr() : unauthCmd_(1) {
    memset(handlers_, 0, sizeof(handlers_));
    handlers_[1] = &HandleMarketReaderHelloReq;
    handlers_[4] = &HandleMarketReaderSearchItemReq;
    handlers_[7] = &HandleMarketReaderRetrieveInstantSaleItemLowestPriceReq;
}

AgentChannelMgr* TheAgentChannelMgr() {
    if (!g_manager) g_manager = new AgentChannelMgr();
    return g_manager;
}

bool AgentChannelMgr::OnAccept(blood::Session* session) {
    LOG(3, 0x20, L"[%s], %s; accepted agent session, sessionId:0x%I64X, portId:%u, sessionIndex:%u",
        kTag, L"AgentSessionHandler::OnAccept",
        session ? session->id : 0, session ? session->portId : 0,
        session ? (u32)(session->id & 0xffffffff) : 0);
    return true;
}

bool AgentChannelMgr::OnConnect(blood::Session* session) {
    LOG(0, 0x26,
        L"[%s], %s; cannot use AgentSessionHandler::OnConnect handler, sessionId:0x%I64X, portId:%u, sessionIndex:%u",
        kTag, L"AgentSessionHandler::OnConnect",
        session ? session->id : 0, session ? session->portId : 0,
        session ? (u32)(session->id & 0xffffffff) : 0);
    return false;
}

void AgentChannelMgr::OnClose(blood::Session* session) {
    if (!session) return;
    blood::Channel* channel = session->GetChannel();
    if (channel && !session->unbound) {
        AgentChannel* agent = static_cast<AgentChannel*>(channel);
        LOG(3, 0x33,
            L"[%s], %s; closed connection with client agent session, agentWid:%u, sessionId:0x%I64X, portId:%u, sessionIndex:%u",
            kTag, L"AgentSessionHandler::OnClose", agent->agentWid,
            session->id, session->portId, (u32)(session->id & 0xffffffff));
        channel->Detach(session, false);
        channel->Release();
    } else {
        LOG(3, 0x36,
            L"[%s], %s; closed connection with unknown agent session, sessionId:0x%I64X, portId:%u, sessionIndex:%u",
            kTag, L"AgentSessionHandler::OnClose",
            session->id, session->portId, (u32)(session->id & 0xffffffff));
    }
}

bool AgentChannelMgr::PacketHandler(blood::Session* session, blood::Packet* packet) {
    if (!packet || !packet->current) return false;
    u16 cmd = blood::Packet_GetCommand(packet);
    if (cmd == 0) {
        LOG(0, 0x3e,
            L"[%s], %s; invalid packet; packet command is null, cmd:0x%p, sessionId:0x%I64X, portId:%u, sessionIndex:%u",
            kTag, L"AgentSessionHandler::PacketHandler", (void*)0,
            session ? session->id : 0, session ? session->portId : 0,
            session ? (u32)(session->id & 0xffffffff) : 0);
        return false;
    }
    blood::Channel* channel = session ? session->GetChannel() : NULL;
    if (channel && !session->unbound) {
        AgentChannel* agent = static_cast<AgentChannel*>(channel);
        bool result = false;
        if (cmd >= 1 && cmd <= 9 && handlers_[cmd]) {
            result = handlers_[cmd](session, packet);
        } else {
            LOG(0, 0x5e,
                L"[%s], %s; invalid packet command of client agent session, command:%d, agentWid:%u, sessionId:0x%I64X, portId:%u, sessionIndex:%u",
                kTag, L"AgentSessionHandler::PacketHandler", (int)cmd, agent->agentWid,
                session->id, session->portId, (u32)(session->id & 0xffffffff));
        }
        channel->Release();
        return result;
    }
    if (channel) channel->Release();
    if (cmd == unauthCmd_ && handlers_[cmd]) return handlers_[cmd](session, packet);
    LOG(0, 0x4f,
        L"[%s], %s; invalid packet command of not authorized session, command:%d, sessionId:0x%I64X, portId:%u, sessionIndex:%u",
        kTag, L"AgentSessionHandler::PacketHandler", (int)cmd,
        session ? session->id : 0, session ? session->portId : 0,
        session ? (u32)(session->id & 0xffffffff) : 0);
    return false;
}

// ---------------------------------------------------------------------------------------------
// Hello (cmd 1).  Request "hhhh": cmd, marketreader version, economy-common version, agentWid.
// Success reply is a single field "h" (2); failure "hh" (3, reason).
// ---------------------------------------------------------------------------------------------
bool HandleMarketReaderHelloReq(blood::Session* session, blood::Packet* packet) {
    static const wchar_t* const kFile = L"AgentPacketHandler.cpp";
    LOG(1, 0x23, L"[%s], %s; <BEGIN PACKET HANDLER>", kPacketTag, kFuncHello);
    u16 cmd = 0, myVersion = 0, commonVersion = 0, agentWid = 0;
    if (blood::Packet_Decompose(packet, "hhhh", &cmd, &myVersion, &commonVersion, &agentWid) == 0) {
        LOG(0, 0x2c, L"[%s], %s; failed to decompose packet", kPacketTag, kFuncHello);
        blood::Session::SendFmt(session, "hh", 3, 2);
        LOG(3, 0x49, L"[%s], %s; sent hello failure ack, agentWid:%u, failReason:%d",
            kPacketTag, kFuncHello, (int)agentWid, 2);
        LOG(1, 0x4b, L"[%s], %s; <END PACKET HANDLER>", kPacketTag, kFuncHello);
        return false;
    }
    LOG(1, 0x31,
        L"[%s], %s; decomposed packet, marketreader-packet-version:%d, economy-common-packet-version:%d, agentWid:%u",
        kPacketTag, kFuncHello, (int)myVersion, (int)commonVersion, (int)agentWid);
    if (myVersion != kMarketReaderPacketVersion || commonVersion != kEconomyCommonPacketVersion) {
        LOG(0, 0x36,
            L"[%s], %s; invalid packet version, my marketreader-packet-version:%d, client version:%d, my economy-common-packet-version:%d, client version:%d",
            kPacketTag, kFuncHello, (int)kMarketReaderPacketVersion, (int)myVersion,
            (int)kEconomyCommonPacketVersion, (int)commonVersion);
        blood::Session::SendFmt(session, "hh", 3, 4);
        LOG(3, 0x49, L"[%s], %s; sent hello failure ack, agentWid:%u, failReason:%d",
            kPacketTag, kFuncHello, (int)agentWid, 4);
        LOG(1, 0x4b, L"[%s], %s; <END PACKET HANDLER>", kPacketTag, kFuncHello);
        return false;
    }
    AgentChannel* channel = new AgentChannel(agentWid);
    channel->Bind(session);
    blood::Session::SendFmt(session, "h", 2);
    LOG(3, 0x42, L"[%s], %s; sent hello success ack, agentWid:%u", kPacketTag, kFuncHello, (int)agentWid);
    LOG(1, 0x44, L"[%s], %s; <END PACKET HANDLER>", kPacketTag, kFuncHello);
    return true;
}

// ---------------------------------------------------------------------------------------------
// Jobs
// ---------------------------------------------------------------------------------------------
bool SearchItemJobInitialize(SearchItemJob* job, blood::Packet* packet) {
    static const wchar_t* const kFile = L"JobContext.cpp";
    memset(job, 0, sizeof(*job));
    u16 cmd = 0;
    u8 searchType = 0, orderType = 0, priceType = 0, saleType = 0;
    u16 read = blood::Packet_Decompose(packet, "hqhqQQQQiqqq", &cmd, &job->tid, &job->wid,
                                       &job->searcherPcId, &searchType, &orderType, &priceType,
                                       &saleType, &job->key.dataId, &job->key.price,
                                       &job->key.unitPrice, &job->key.indexId);
    if (read == 0) {
        LOG(0, 0x50, L"[%s], %s; failed to decompose packet", kJobTag, L"SearchItemJob::Initialize");
        return false;
    }
    job->key.searcherPcId = job->searcherPcId;
    job->key.searchType = searchType;
    job->key.orderType = orderType;
    job->key.priceType = priceType;
    job->key.saleType = saleType;
    LOG(1, 0x53,
        L"[%s], %s; decomposed packet, tid:0x%I64X, wid:%d, searcherPcId:0x%I64X, searchType:%d, orderType:%d, priceType:%d, searchKey-saleType:%d, searchKey-itemDataId:%d, searchKey-salePrice:%I64d, searchKey-unitPrice:%I64d, searchKey-indexId:0x%I64X",
        kJobTag, L"SearchItemJob::Initialize", job->tid, (int)job->wid, job->searcherPcId,
        (int)searchType, (int)orderType, (int)priceType, (int)saleType, job->key.dataId,
        (i64)job->key.price, (i64)job->key.unitPrice, job->key.indexId);
    return true;
}

namespace {
// verifyParameter (original sub_3B70): fail reason 5 on invalid parameters / search key.
bool SearchJobVerify(SearchItemJob* job, u16* reason) {
    if (job->wid < 1 || job->searcherPcId < 1 || job->key.searchType < 1 ||
        job->key.searchType > 3 || job->key.orderType < 1 || job->key.orderType > 2 ||
        job->key.priceType < 1 || job->key.priceType > 2 || job->key.saleType < 1 ||
        job->key.dataId < 1) {
        LOG(0, 0x8a,
            L"[%s], %s; invalid parameter, tid:0x%I64X, wid:%d, searcherPcId:0x%I64X, searchType:%d, orderType:%d, priceType:%d, searchKey-saleType:%d, searchKey-itemDataId:%d, searchKey-salePrice:%I64d, searchKey-unitPrice:%I64d, searchKey-indexId:0x%I64X",
            kJobTag, L"SearchItemJob::verifyParameter", job->tid, (int)job->wid, job->searcherPcId,
            (int)job->key.searchType, (int)job->key.orderType, (int)job->key.priceType,
            (int)job->key.saleType, job->key.dataId, (i64)job->key.price,
            (i64)job->key.unitPrice, job->key.indexId);
        *reason = 5;
        return false;
    }
    if ((job->key.searchType == 2 || job->key.searchType == 3) &&
        (job->key.price < 1 || job->key.unitPrice < 1 || job->key.indexId < 1)) {
        LOG(0, 0x93,
            L"[%s], %s; invalid search key, tid:0x%I64X, wid:%d, searcherPcId:0x%I64X, searchType:%d, orderType:%d, priceType:%d, searchKey-saleType:%d, searchKey-itemDataId:%d, searchKey-salePrice:%I64d, searchKey-unitPrice:%I64d, searchKey-indexId:0x%I64X",
            kJobTag, L"SearchItemJob::verifyParameter", job->tid, (int)job->wid, job->searcherPcId,
            (int)job->key.searchType, (int)job->key.orderType, (int)job->key.priceType,
            (int)job->key.saleType, job->key.dataId, (i64)job->key.price,
            (i64)job->key.unitPrice, job->key.indexId);
        *reason = 5;
        return false;
    }
    return true;
}

int MaxRows() {
    blood::Daemon* daemon = blood::Daemon::Instance();
    blood::DaemonConfig* config = daemon ? daemon->GetConfig() : NULL;
    int n = config ? config->MaxSearchCount() : 0;
    return n > 0 ? n : 8;
}
} // namespace

bool SearchItemJobHandle(SearchItemJob* job, int* failReason) {
    u16 reason = 0;
    if (!SearchJobVerify(job, &reason)) { *failReason = reason; return false; }
    job->key.searchCount = MaxRows();
    job->rows = static_cast<SearchRow*>(calloc(static_cast<size_t>(MaxRows()), sizeof(SearchRow)));
    job->rowCount = 0;
    int dbRet = 0;
    if (!SearchItem(&dbRet, job->key, job->rows, MaxRows(), &job->rowCount) || dbRet != 0) {
        LOG(0, 0xa0,
            L"[%s], %s; failed to search item, dbRetValue:%d, tid:0x%I64X, wid:%d, searcherPcId:0x%I64X, itemDataId:%d",
            kJobTag, L"SearchItemJob::handleJob", dbRet, job->tid, (int)job->wid,
            job->searcherPcId, job->key.dataId);
        *failReason = 3;
        return false;
    }
    return true;
}

bool SearchItemJobReplySuccess(SearchItemJob* job, blood::Session* session) {
    // Reply format (original): the first two characters 'h','i' are the fragment header
    // written by FragmentPacketSplitter, hence startIndex = 2.
    static const char* const kFormat =
        "hiqhQiqqqQiqqqCqQhsqqqqQqiQiis;";
    blood::PacketComposer composer(5, kFormat, 2);
    if (!composer.NewBuffer()) {
        LOG(0, 0x6a,
            L"[%s], %s; failed to compose search result packet, tid:0x%I64X, wid:%d, searcherPcId:0x%I64X, itemDataId:%d",
            kJobTag, L"SearchItemJob::ReplySuccess", job->tid, (int)job->wid,
            job->searcherPcId, job->key.dataId);
        return false;
    }
    const bool reverse = (job->key.searchType == 3);
    const SearchRow* first = job->rowCount > 0
        ? &job->rows[reverse ? job->rowCount - 1 : 0] : NULL;
    const SearchRow* last = job->rowCount > 0
        ? &job->rows[reverse ? 0 : job->rowCount - 1] : NULL;
    composer.Compose(12,
        static_cast<u64>(job->tid), static_cast<int>(job->wid),
        first ? static_cast<int>(first->saleType) : 0,
        first ? static_cast<int>(first->dataId) : 0,
        first ? static_cast<u64>(first->salePrice) : 0ULL,
        first ? static_cast<u64>(first->unitPrice) : 0ULL,
        first ? static_cast<u64>(first->indexId) : 0ULL,
        last ? static_cast<int>(last->saleType) : 0,
        last ? static_cast<int>(last->dataId) : 0,
        last ? static_cast<u64>(last->salePrice) : 0ULL,
        last ? static_cast<u64>(last->unitPrice) : 0ULL,
        last ? static_cast<u64>(last->indexId) : 0ULL);
    composer.util.BeginRepeat(&composer.packet);
    int start = (job->key.searchType == 3) ? job->rowCount - 1 : 0;
    int step = (job->key.searchType == 3) ? -1 : 1;
    for (int i = 0; i < job->rowCount; ++i) {
        const SearchRow* r = &job->rows[start + i * step];
        if (composer.Free() < 0x80) composer.NewBuffer();
        composer.Compose(15,
            static_cast<u64>(r->indexId), static_cast<int>(r->saleType2),
            static_cast<int>(r->sellerWid), const_cast<wchar_t*>(r->sellerName),
            static_cast<u64>(r->salePrice), static_cast<u64>(r->unitPrice),
            static_cast<u64>(r->bidUnitPrice), static_cast<u64>(r->topBidPrice),
            static_cast<int>(r->saleType2), static_cast<u64>(r->searcherBidId),
            static_cast<int>(r->remainingSeconds), static_cast<int>(r->itemType),
            static_cast<int>(r->dataId), static_cast<int>(r->amount),
            const_cast<wchar_t*>(r->itemXml));
        composer.util.NextElement();
    }
    composer.util.EndRepeat();
    composer.Finalize();
    blood::Session::SendPacketPtr(session, &composer.packet);
    LOG(3, 0x71,
        L"[%s], %s; sent search item success ack, tid:0x%I64X, wid:%d, searcherPcId:0x%I64X, itemDataId:%d",
        kJobTag, L"SearchItemJob::ReplySuccess", job->tid, (int)job->wid,
        job->searcherPcId, job->key.dataId);
    return true;
}

void SearchItemJobReplyFailure(SearchItemJob* job, blood::Session* session, u16 reason) {
    blood::Session::SendFmt(session, "hqhE", 6, static_cast<u64>(job->tid),
                            static_cast<int>(job->wid), static_cast<int>(reason));
    LOG(3, 0x7e,
        L"[%s], %s; sent search item failure ack, tid:0x%I64X, wid:%d, searcherPcId:0x%I64X, itemDataId:%d, failReason:%d",
        kJobTag, L"SearchItemJob::ReplyFailure", job->tid, (int)job->wid,
        job->searcherPcId, job->key.dataId, (int)reason);
}

bool LowestPriceJobInitialize(RetrieveLowestPriceJob* job, blood::Packet* packet) {
    memset(job, 0, sizeof(*job));
    u16 cmd = 0;
    u16 read = blood::Packet_Decompose(packet, "hqhi", &cmd, &job->tid, &job->wid, &job->itemDataId);
    if (read == 0) {
        LOG(0, 0x16e, L"[%s], %s; failed to decompose packet", kJobTag,
            L"RetrieveInstantSaleItemLowestPriceJob::Initialize");
        return false;
    }
    LOG(1, 0x176, L"[%s], %s; decomposed packet, tid:0x%I64X, wid:%d, itemDataId:%d",
        kJobTag, L"RetrieveInstantSaleItemLowestPriceJob::Initialize", job->tid,
        (int)job->wid, job->itemDataId);
    return true;
}

bool LowestPriceJobHandle(RetrieveLowestPriceJob* job, int* failReason) {
    if (job->wid < 1 || job->itemDataId < 1) {
        LOG(0, 0x18a, L"[%s], %s; invalid parameter, tid:0x%I64X, wid:%d, itemDataId:%d",
            kJobTag, L"RetrieveInstantSaleItemLowestPriceJob::verifyParameter",
            job->tid, (int)job->wid, job->itemDataId);
        *failReason = 5;
        return false;
    }
    int dbRet = 0;
    if (!RetrieveInstantSaleItemLowestPrice(&dbRet, job->itemDataId, &job->price) || dbRet != 0) {
        LOG(0, 0x197,
            L"[%s], %s; failed to retrieve instant sale item lowest price, dbRetValue:%d, tid:0x%I64X, wid:%d, itemDataId:%d",
            kJobTag, L"RetrieveInstantSaleItemLowestPriceJob::handleJob", dbRet,
            job->tid, (int)job->wid, job->itemDataId);
        *failReason = 6;
        return false;
    }
    return true;
}

bool LowestPriceJobReplySuccess(RetrieveLowestPriceJob* job, blood::Session* session) {
    blood::Session::SendFmt(session, "hqhiq", 8, static_cast<u64>(job->tid),
                            static_cast<int>(job->wid), job->itemDataId,
                            static_cast<u64>(job->price));
    LOG(3, 0x19e,
        L"[%s], %s; sent retrieve instant sale item lowest price success ack, tid:0x%I64X, wid:%d, itemDataId:%d",
        kJobTag, L"RetrieveInstantSaleItemLowestPriceJob::ReplySuccess", job->tid,
        (int)job->wid, job->itemDataId);
    return true;
}

void LowestPriceJobReplyFailure(RetrieveLowestPriceJob* job, blood::Session* session, u16 reason) {
    blood::Session::SendFmt(session, "hqhiE", 9, static_cast<u64>(job->tid),
                            static_cast<int>(job->wid), job->itemDataId,
                            static_cast<int>(reason));
    LOG(3, 0x1a8,
        L"[%s], %s; sent retrieve instant sale item lowest price failure ack, tid:0x%I64X, wid:%d, itemDataId:%d, failReason:%d",
        kJobTag, L"RetrieveInstantSaleItemLowestPriceJob::ReplyFailure", job->tid,
        (int)job->wid, job->itemDataId, (int)reason);
}

// ---------------------------------------------------------------------------------------------
// Request handlers (cmd 4 and 7).
// ---------------------------------------------------------------------------------------------
bool HandleMarketReaderSearchItemReq(blood::Session* session, blood::Packet* packet) {
    static const wchar_t* const kFile = L"AgentPacketHandler.cpp";
    LOG(1, 0x51, L"[%s], %s; <BEGIN PACKET HANDLER>", kPacketTag, kFuncSearch);
    SearchItemJob job;
    if (SearchItemJobInitialize(&job, packet)) {
        int reason = 0;
        if (!SearchItemJobHandle(&job, &reason)) {
            SearchItemJobReplyFailure(&job, session, static_cast<u16>(reason));
        } else if (!SearchItemJobReplySuccess(&job, session)) {
            SearchItemJobReplyFailure(&job, session, 2);
        }
        free(job.rows);
    }
    LOG(1, 0x62, L"[%s], %s; <END PACKET HANDLER>", kPacketTag, kFuncSearch);
    return true;
}

bool HandleMarketReaderRetrieveInstantSaleItemLowestPriceReq(blood::Session* session,
                                                             blood::Packet* packet) {
    LOG(1, 0x68, L"[%s], %s; <BEGIN PACKET HANDLER>", kPacketTag, kFuncLowest);
    RetrieveLowestPriceJob job;
    if (LowestPriceJobInitialize(&job, packet)) {
        int reason = 0;
        if (!LowestPriceJobHandle(&job, &reason))
            LowestPriceJobReplyFailure(&job, session, static_cast<u16>(reason));
        else
            LowestPriceJobReplySuccess(&job, session);
    }
    LOG(1, 0x78, L"[%s], %s; <END PACKET HANDLER>", kPacketTag, kFuncLowest);
    return true;
}

} // namespace market
