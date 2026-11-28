// MarketDB - usp_SearchItemByDataID_* and usp_RetrieveInstantSaleItemLowestPrice.
// Original: MarketDB.cpp (RVA 0x4D50 / 0x5DF0).  The SQL text, parameter order, bind types and
// log lines are preserved; the free functions drive BloodLib's DbTransaction wrapper.
#include "MarketDB.h"
#include "../BloodLib/Log.h"

SOURCE_FILE("MarketDB.cpp");

namespace market {

namespace {
const wchar_t* const kTag = L"market db";

void ResetStatement(blood::DbTransaction* tx) {
    if (!tx) return;
    tx->prepared = false;
    tx->colsBound = false;
}

bool Finish(blood::DbTransaction* tx, int* dbRet) {
    ResetStatement(tx);
    blood::Db::ReleaseTransaction(tx);
    return *dbRet == 0;
}

bool BindParam(blood::DbTransaction* tx, int index, int io, const void* value, int bufLen,
               int colSize, int sqlType, int cType) {
    static thread_local SQLLEN indicators[32];
    indicators[index & 31] = 0;
    return tx->BindParam(index, io, const_cast<void*>(value), bufLen, colSize, sqlType,
                         cType, &indicators[index & 31]);
}

// The 22 result columns of both search procedures, in SELECT order.
struct RawRow {
    int  c01SaleType, c02DataId, c06SaleId, c07SaleType, c10SalePrice2, c11UnitPrice2;
    short c08SellerWid;
    i64  c03SalePrice, c04UnitPrice, c05IndexId, c12BidUnitPrice, c13TopBidPrice;
    int  c14IsSeller, c15IsTopBidder, c16BidExistence;
    i64  c17SearcherBidId;
    SQL_TIMESTAMP_STRUCT c18Expiration;
    int  c19ItemType, c20ItemDataId, c21Amount;
    wchar_t c09SellerName[64];
    wchar_t c22ItemXml[1024];
};

bool BindSearchColumns(blood::DbTransaction* tx, RawRow* r, SQLLEN* ind) {
    bool ok = true;
    ok &= tx->BindCol(1, SQL_C_SLONG, &r->c01SaleType, sizeof(int), &ind[0]);
    ok &= tx->BindCol(2, SQL_C_SLONG, &r->c02DataId, sizeof(int), &ind[1]);
    ok &= tx->BindCol(3, SQL_C_SBIGINT, &r->c03SalePrice, sizeof(i64), &ind[2]);
    ok &= tx->BindCol(4, SQL_C_SBIGINT, &r->c04UnitPrice, sizeof(i64), &ind[3]);
    ok &= tx->BindCol(5, SQL_C_SBIGINT, &r->c05IndexId, sizeof(i64), &ind[4]);
    ok &= tx->BindCol(6, SQL_C_SBIGINT, &r->c06SaleId, sizeof(i64), &ind[5]);
    ok &= tx->BindCol(7, SQL_C_SLONG, &r->c07SaleType, sizeof(int), &ind[6]);
    ok &= tx->BindCol(8, SQL_C_SSHORT, &r->c08SellerWid, sizeof(short), &ind[31]);
    ok &= tx->BindCol(9, SQL_C_WCHAR, r->c09SellerName, sizeof(r->c09SellerName), &ind[8]);
    ok &= tx->BindCol(10, SQL_C_SLONG, &r->c10SalePrice2, sizeof(int), &ind[9]);
    ok &= tx->BindCol(11, SQL_C_SLONG, &r->c11UnitPrice2, sizeof(int), &ind[10]);
    ok &= tx->BindCol(12, SQL_C_SBIGINT, &r->c12BidUnitPrice, sizeof(i64), &ind[11]);
    ok &= tx->BindCol(13, SQL_C_SBIGINT, &r->c13TopBidPrice, sizeof(i64), &ind[12]);
    ok &= tx->BindCol(14, SQL_C_SLONG, &r->c14IsSeller, sizeof(int), &ind[13]);
    ok &= tx->BindCol(15, SQL_C_SLONG, &r->c15IsTopBidder, sizeof(int), &ind[14]);
    ok &= tx->BindCol(16, SQL_C_SLONG, &r->c16BidExistence, sizeof(int), &ind[15]);
    ok &= tx->BindCol(17, SQL_C_SBIGINT, &r->c17SearcherBidId, sizeof(i64), &ind[16]);
    ok &= tx->BindCol(18, SQL_C_TYPE_TIMESTAMP, &r->c18Expiration, sizeof(SQL_TIMESTAMP_STRUCT), &ind[17]);
    ok &= tx->BindCol(19, SQL_C_SLONG, &r->c19ItemType, sizeof(int), &ind[18]);
    ok &= tx->BindCol(20, SQL_C_SLONG, &r->c20ItemDataId, sizeof(int), &ind[19]);
    ok &= tx->BindCol(21, SQL_C_SLONG, &r->c21Amount, sizeof(int), &ind[20]);
    ok &= tx->BindCol(22, SQL_C_WCHAR, r->c22ItemXml, sizeof(r->c22ItemXml), &ind[21]);
    return ok;
}

void StoreRow(SearchRow* out, const RawRow* r, const SQLLEN* ind) {
    memset(out, 0, sizeof(*out));
    out->saleType = static_cast<u8>(r->c01SaleType);
    out->saleType2 = static_cast<u8>(r->c07SaleType);
    out->sellerWid = static_cast<u16>(r->c08SellerWid);
    wcscpy_s(out->sellerName, 64, r->c09SellerName);
    out->salePrice = static_cast<u64>(r->c03SalePrice);
    out->unitPrice = static_cast<u64>(r->c04UnitPrice);
    out->bidUnitPrice = static_cast<u64>(r->c12BidUnitPrice);
    out->topBidPrice = static_cast<u64>(r->c13TopBidPrice);
    out->indexId = static_cast<u64>(r->c05IndexId);
    out->saleId = static_cast<u64>(r->c06SaleId);
    out->isSeller = static_cast<u8>(r->c14IsSeller);
    out->searcherBidId = ind[16] == SQL_NULL_DATA ? 0 : static_cast<u64>(r->c17SearcherBidId);
    time_t expiration = ind[17] == SQL_NULL_DATA ? (time_t)-1 : blood::Db::TimestampToTime(r->c18Expiration);
    out->remainingSeconds = expiration > 0 ? static_cast<int>(expiration - time(NULL)) : 0;
    out->itemType = static_cast<u8>(r->c19ItemType);
    out->dataId = r->c20ItemDataId;
    out->amount = r->c21Amount;
    wcscpy_s(out->itemXml, 1024, r->c22ItemXml);
}
} // namespace

bool SearchItem(int* dbRet, const SearchKey& key, SearchRow* rows, int maxRows, int* outCount) {
    static const wchar_t* const kFunc = L"MarketDB::SearchItem";
    *dbRet = 0;
    *outCount = 0;
    blood::DbTransaction* tx = blood::Db::AcquireTransaction(kMarketDbId);
    if (!tx) {
        *dbRet = 1;
        LOG(0, 0x1e, L"[%s], %s; failed to acquire transaction, dbId:%d", kTag, kFunc, kMarketDbId);
        return false;
    }
    ResetStatement(tx);
    const wchar_t* query = key.priceType == 1
        ? L"{?=CALL dbo.usp_SearchItemByDataID_SalePrice(?,?,?,?,?,?,?,?)}"
        : L"{?=CALL dbo.usp_SearchItemByDataID_UnitPrice(?,?,?,?,?,?,?,?)}";
    if (!tx->Prepare(query)) {
        LOG(0, 0x31, L"[%s], %s; failed to prepare sql, query:%s", kTag, kFunc, query);
        return Finish(tx, dbRet);
    }
    SQLLEN retInd = 0;
    SQLLEN ind[32];
    for (int i = 0; i < 32; ++i) ind[i] = 0;
    i64 pcid = static_cast<i64>(key.searcherPcId);
    int count = key.searchCount;
    int dataId = key.dataId;
    i64 price = static_cast<i64>(key.priceType == 1 ? key.price : key.unitPrice);
    i64 indexId = static_cast<i64>(key.indexId);
    bool bound = true;
    bound &= tx->BindParam(1, SQL_PARAM_OUTPUT, dbRet, 0, 0, SQL_INTEGER, SQL_C_SLONG, &retInd);
    bound &= BindParam(tx, 2, SQL_PARAM_INPUT, &pcid, sizeof(pcid), 20, SQL_BIGINT, SQL_C_SBIGINT);
    bound &= BindParam(tx, 3, SQL_PARAM_INPUT, &count, sizeof(count), 10, SQL_INTEGER, SQL_C_SLONG);
    bound &= BindParam(tx, 4, SQL_PARAM_INPUT, &key.searchType, 1, 3, SQL_TINYINT, SQL_C_UTINYINT);
    bound &= BindParam(tx, 5, SQL_PARAM_INPUT, &key.orderType, 1, 3, SQL_TINYINT, SQL_C_UTINYINT);
    bound &= BindParam(tx, 6, SQL_PARAM_INPUT, &key.saleType, 1, 3, SQL_TINYINT, SQL_C_UTINYINT);
    bound &= BindParam(tx, 7, SQL_PARAM_INPUT, &dataId, sizeof(dataId), 10, SQL_INTEGER, SQL_C_SLONG);
    bound &= BindParam(tx, 8, SQL_PARAM_INPUT, &price, sizeof(price), 20, SQL_BIGINT, SQL_C_SBIGINT);
    bound &= BindParam(tx, 9, SQL_PARAM_INPUT, &indexId, sizeof(indexId), 20, SQL_BIGINT, SQL_C_SBIGINT);
    if (!bound) {
        LOG(0, 0x44, L"[%s], %s; failed to bind parameter", kTag, kFunc);
        return Finish(tx, dbRet);
    }
    RawRow raw;
    memset(&raw, 0, sizeof(raw));
    if (!BindSearchColumns(tx, &raw, ind)) {
        LOG(0, 0x44, L"[%s], %s; failed to bind parameter", kTag, kFunc);
        return Finish(tx, dbRet);
    }
    if (!tx->Execute()) {
        LOG(0, 0x35, L"[%s], %s; failed to execute stored procedure, dbRetValue:%d", kTag, kFunc, *dbRet);
        return Finish(tx, dbRet);
    }
    int fetched = 0;
    for (;;) {
        int rc = tx->Fetch();
        if (rc != 1) break;
        if (fetched < maxRows) StoreRow(&rows[fetched], &raw, ind);
        ++fetched;
    }
    *outCount = fetched < maxRows ? fetched : maxRows;
    ResetStatement(tx);
    blood::Db::ReleaseTransaction(tx);
    return *dbRet == 0;
}

bool RetrieveInstantSaleItemLowestPrice(int* dbRet, int itemDataId, u64* lowestPrice) {
    static const wchar_t* const kFunc = L"MarketDB::RetrieveInstantSaleItemLowestPrice";
    *dbRet = 0;
    *lowestPrice = 0;
    blood::DbTransaction* tx = blood::Db::AcquireTransaction(kMarketDbId);
    if (!tx) {
        *dbRet = 1;
        LOG(0, 0x1e, L"[%s], %s; failed to acquire transaction, dbId:%d", kTag, kFunc, kMarketDbId);
        return false;
    }
    ResetStatement(tx);
    const wchar_t* query = L"{?=CALL dbo.usp_RetrieveInstantSaleItemLowestPrice(?,?)}";
    if (!tx->Prepare(query)) {
        LOG(0, 0x31, L"[%s], %s; failed to prepare sql, query:%s", kTag, kFunc, query);
        return Finish(tx, dbRet);
    }
    SQLLEN retInd = 0, inInd = 0, outInd = 0;
    i64 output = 0;
    bool bound = true;
    bound &= tx->BindParam(1, SQL_PARAM_OUTPUT, dbRet, 0, 0, SQL_INTEGER, SQL_C_SLONG, &retInd);
    bound &= tx->BindParam(2, SQL_PARAM_INPUT, &itemDataId, sizeof(itemDataId), 10,
                           SQL_INTEGER, SQL_C_SLONG, &inInd);
    bound &= tx->BindParam(3, SQL_PARAM_OUTPUT, &output, 0, 0, SQL_BIGINT, SQL_C_SBIGINT, &outInd);
    if (!bound) {
        LOG(0, 0x44, L"[%s], %s; failed to bind parameter", kTag, kFunc);
        return Finish(tx, dbRet);
    }
    if (!tx->Execute()) {
        LOG(0, 0x35, L"[%s], %s; failed to execute stored procedure, dbRetValue:%d", kTag, kFunc, *dbRet);
        return Finish(tx, dbRet);
    }
    *lowestPrice = static_cast<u64>(output);
    ResetStatement(tx);
    blood::Db::ReleaseTransaction(tx);
    return *dbRet == 0;
}

} // namespace market
