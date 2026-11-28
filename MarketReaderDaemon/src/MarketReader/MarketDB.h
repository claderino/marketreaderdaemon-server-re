// MarketDB - stored-procedure access to MarketDB (original: MarketDB.cpp).
#pragma once
#include "../BloodLib/Db.h"
#include <time.h>

namespace market {

using blood::u8; using blood::u16; using blood::u32; using blood::u64;
using blood::i8; using blood::i16; using blood::i32; using blood::i64;

const int kMarketDbId = 1;   // the daemon opens one database connection pool

// One row of usp_SearchItemByDataID_SalePrice / _UnitPrice.
struct SearchRow {
    u8  saleType;            // +0x00 index/row sale type
    u8  saleType2;           // +0x01 Sale.SaleType
    u16 sellerWid;           // +0x02
    wchar_t sellerName[64];  // +0x04
    u64 salePrice;           // +0x84
    u64 unitPrice;
    u64 bidUnitPrice;
    u64 topBidPrice;
    u64 indexId;
    u64 saleId;
    u8  isSeller;
    u64 searcherBidId;
    int remainingSeconds;
    u8  itemType;
    int dataId;
    int amount;
    wchar_t itemXml[1024];
};

// Inputs of the search stored procedures.
struct SearchKey {
    u64 searcherPcId;
    int searchCount;
    u8  searchType;
    u8  orderType;
    u8  priceType;
    u8  saleType;
    int dataId;
    u64 price;       // salePrice or unitPrice depending on priceType
    u64 unitPrice;   // the third q field of the request (kept for parity)
    u64 indexId;
};

bool SearchItem(int* dbRet, const SearchKey& key, SearchRow* rows, int maxRows, int* outCount);
bool RetrieveInstantSaleItemLowestPrice(int* dbRet, int itemDataId, u64* lowestPrice);

} // namespace market
