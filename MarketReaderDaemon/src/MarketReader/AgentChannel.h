// Agent channel / packet handlers (original: AgentChannel.cpp, AgentPacketHandler.cpp).
#pragma once
#include "../BloodLib/BloodLib.h"
#include "../BloodLib/Channel.h"
#include "../BloodLib/Network.h"
#include "../BloodLib/Packet.h"
#include "../BloodLib/Session.h"
#include "MarketDB.h"

namespace market {

using blood::u8; using blood::u16; using blood::u32; using blood::u64;
using blood::i8; using blood::i16; using blood::i32; using blood::i64;

class AgentChannel : public blood::Channel {
public:
    explicit AgentChannel(u16 agentWid);
    u64 GetChannelValue() override { return agentWid; }
    u16 agentWid;
};

// bool Handler(Session*, Packet*)
bool HandleMarketReaderHelloReq(blood::Session* session, blood::Packet* packet);
bool HandleMarketReaderSearchItemReq(blood::Session* session, blood::Packet* packet);
bool HandleMarketReaderRetrieveInstantSaleItemLowestPriceReq(blood::Session* session,
                                                              blood::Packet* packet);

class AgentChannelMgr : public blood::ChannelManager {
public:
    AgentChannelMgr();
    bool OnAccept(blood::Session* session) override;
    bool OnConnect(blood::Session* session) override;
    void OnClose(blood::Session* session) override;
    bool PacketHandler(blood::Session* session, blood::Packet* packet) override;

    blood::PacketHandlerFn handlers_[10];
    int unauthCmd_;
};

AgentChannelMgr* TheAgentChannelMgr();

// The two jobs, exposed for the handler table.
struct SearchItemJob {
    u64 tid;
    u16 wid;
    u64 searcherPcId;
    u8  searchType;
    u8  orderType;
    u8  priceType;
    SearchKey key;
    SearchRow* rows;
    int rowCount;
};

struct RetrieveLowestPriceJob {
    u64 tid;
    u16 wid;
    int itemDataId;
    u64 price;
};

bool SearchItemJobInitialize(SearchItemJob* job, blood::Packet* packet);
bool SearchItemJobHandle(SearchItemJob* job, int* failReason);
bool SearchItemJobReplySuccess(SearchItemJob* job, blood::Session* session);
void SearchItemJobReplyFailure(SearchItemJob* job, blood::Session* session, u16 reason);

bool LowestPriceJobInitialize(RetrieveLowestPriceJob* job, blood::Packet* packet);
bool LowestPriceJobHandle(RetrieveLowestPriceJob* job, int* failReason);
bool LowestPriceJobReplySuccess(RetrieveLowestPriceJob* job, blood::Session* session);
void LowestPriceJobReplyFailure(RetrieveLowestPriceJob* job, blood::Session* session, u16 reason);

} // namespace market
