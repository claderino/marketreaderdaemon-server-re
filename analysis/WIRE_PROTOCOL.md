# Wire protocol (recovered from the original binary and confirmed by differential tests)

Framing: `[u16 len (includes itself)][u16 cmd][fields...]`, little-endian.
Large replies use 8-byte fragment headers `[u16 len][u16 cmd][u32 total/0xFFFFFFFF/0]`.
Field chars: `c/Q` u8, `h/E/U/C/u` u16, `i/d` u32, `q` u64, `s` u16+UTF-16, `b/K` u16+bytes,
`C...;` repeat block.

## Agent port (one listener, production 20400)

| cmd | direction | format | meaning |
|-----|-----------|--------|---------|
| 1 | C->S | `hhhh` | hello: cmd, marketreader version (11), economy-common version (10), agentWid |
| 2 | S->C | `h` | hello success (just cmd 2) |
| 3 | S->C | `hh` | hello failure: cmd 3, reason (2=decompose, 4=version) |
| 4 | C->S | `hqhqQQQQiqqq` | search: tid, wid, searcherPcId, searchType(1..3), orderType(1..2), priceType(1..2), saleType, dataId, salePrice, unitPrice, indexId |
| 5 | S->C | `hiqhQiqqqQiqqqCqQhsqqqqQqiQiis;` | search success, fragment header (`h`=cmd, `i`=total), first/last row summary, repeated result rows |
| 6 | S->C | `hqhE` | search failure: tid, wid, reason (3=DB, 5=parameter) |
| 7 | C->S | `hqhi` | lowest price: tid, wid, itemDataId |
| 8 | S->C | `hqhiq` | lowest price success: tid, wid, itemDataId, price |
| 9 | S->C | `hqhiE` | lowest price failure: tid, wid, itemDataId, reason (5=parameter, 6=DB) |

Search result element format (`C` block, 15 fields):
`q Q h s q q q q Q q i Q i i s` = indexId, saleType, sellerWid, sellerName, salePrice,
unitPrice, bidUnitPrice, topBidPrice, saleType, searcherBidId, seconds-until-expiration,
itemType, itemDataId, amount, itemXml.

A session is "authorized" only after a successful cmd 1; before that only cmd 1 is dispatched.
Handler table (RVA 0x43210 in the original): cmd 1, 4 and 7.

## SQL (ODBC, `{?=CALL ...}`)

- `usp_SearchItemByDataID_SalePrice` / `_UnitPrice` params (1-based, 1 = return value):
  2 SearcherPCID (bigint), 3 SearchCount (int, from `max-search-count`), 4 SearchType,
  5 OrderType, 6 SaleType, 7 DataID, 8 price (salePrice if priceType=1 else unitPrice),
  9 IndexID. 22 result columns are bound in SELECT order (see `db/procs/*.sql`).
- `usp_RetrieveInstantSaleItemLowestPrice`: 2 ItemDataID, 3 LowestPrice OUTPUT.
