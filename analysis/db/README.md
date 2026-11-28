# Database

Production DB: `MarketDB` on `WIN-TCL813L8OKK\SQLEXPRESS`, connection string in
`D:\service\DBConfig\Market_readerd.cfg` (secret, never copied into this repo).
All reverse-engineering test writes used `MarketDB_RE`, restored from a read-only backup of
`MarketDB` into `localhost\SQLEXPRESS`.

`analysis/db/procs/*.sql` contains the three stored procedures used by the daemon:
- `usp_SearchItemByDataID_SalePrice`
- `usp_SearchItemByDataID_UnitPrice`
- `usp_RetrieveInstantSaleItemLowestPrice`

Test data (inserted into `MarketDB_RE` only):

```sql
-- one Sale / SaleItem / IndexForSearch row per result
insert into dbo.Sale (PawnID,SaleType,SellerWID,SellerPCID,SellerAccountID,SellerWorldName,
    SellerName,SalePrice,UnitPrice,BidUnitPrice,TopBidPrice,SaleStatus,
    RegistrationTime,LastStatusUpdateTime,SaleExpirationTime)
values (1,2,77,5555,NEWID(),N'World',N'Seller',12345,1000,0,0,2,
    GETDATE(),GETDATE(),DATEADD(day,1,GETDATE()));
-- SaleID = SCOPE_IDENTITY()
insert into dbo.SaleItem (SaleID,CommonCategory,FirstCategory,SecondCategory,ThirdCategory,
    ItemType,InstanceID,DataID,Level,Exp,Amount,Grade,EquipLevel,ItemXmlData)
values (@sid,1,1,1,1,1,1,7777,1,0,1,1,1,N'<item/>');
insert into dbo.IndexForSearch (SaleID,SaleType,FirstCategory,SecondCategory,ThirdCategory,
    DataID,Level,Exp,Grade,EquipLevel,SalePrice,UnitPrice,SaleExpirationTime)
values (@sid,2,1,1,1,7777,1,0,1,1,12345,1000,DATEADD(day,1,GETDATE()));
```
