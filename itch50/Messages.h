#pragma once

#include <cstdint>

namespace ll::itch50 {

#pragma pack(push, 1)

// Big Endian
struct SystemEventMsg {
    uint16_t stockLocate;
    uint16_t trackingNum;
    char timestamp[6];
    char eventCode;
};

struct StockDirectoryMsg {
    uint16_t stockLocate;
    uint16_t trackingNum;
    char timestamp[6];
    char stock[8];
    char marketCategory;
    char finStatusInd;
    uint32_t roundLotSize;
    char roundLotsOnly;
    char issueClass;
    char issueSubtype[2];
    char authenticity;
    char shortSaleThresholdInd;
    char ipoFlag;
    char luldRefPriceTier;
    char etpFlag;
    uint32_t etpLeverageFactor;
    char inverseIndicator;
};

struct StockTradingActionMsg {
    uint16_t stockLocate;
    uint16_t trackingNum;
    char timestamp[6];
    char stock[8];
    char tradingState;
    char reserved;
    char reason[4];
};

struct RegShoShortSaleMsg {
    uint16_t locateCode;
    uint16_t trackingNum;
    char timestamp[6];
    char stock[8];
    char regShoAction;
};

struct AddOrderMsg {
    uint16_t stockLocate;
    uint16_t trackingNum;
    char timestamp[6];
    uint64_t orderRefNum;
    char side;
    uint32_t quantity;
    char stock[8];
    uint32_t price;
};

struct AddOrderAttrMsg {
    uint16_t stockLocate;
    uint16_t trackingNum;
    char timestamp[6];
    uint64_t orderRefNum;
    char side;
    uint32_t quantity;
    char stock[8];
    uint32_t price;
    char attribution[4];
};

struct OrderExecutedMsg {
    uint16_t stockLocate;
    uint16_t trackingNum;
    char timestamp[6];
    uint64_t orderRefNum;
    uint32_t executedShares;
    uint64_t matchNum;
};

struct OrderExecutedWithPriceMsg {
    uint16_t stockLocate;
    uint16_t trackingNum;
    char timestamp[6];
    uint64_t orderRefNum;
    uint32_t executedShares;
    uint64_t matchNum;
    char printable;
    uint32_t execPrice;
};

struct OrderCancelMsg {
    uint16_t stockLocate;
    uint16_t trackingNum;
    char timestamp[6];
    uint64_t orderRefNum;
    uint32_t cancelledShares;
};

struct OrderDeleteMsg {
    uint16_t stockLocate;
    uint16_t trackingNum;
    char timestamp[6];
    uint64_t orderRefNum;
};

struct OrderReplaceMsg {
    uint16_t stockLocate;
    uint16_t trackingNum;
    char timestamp[6];
    uint64_t origOrderRefNum;
    uint64_t newOrderRefNum;
    uint32_t quantity;
    uint32_t price;
};

struct TradeMsg {
    uint16_t stockLocate;
    uint16_t trackingNum;
    char timestamp[6];
    uint64_t orderRefNum;
    char side;
    uint32_t quantity;
    char stock[8];
    uint32_t price;
    uint64_t matchNum;
};

struct CrossTradeMsg {
    uint16_t stockLocate;
    uint16_t trackingNum;
    char timestamp[6];
    uint64_t quantity;
    char stock[8];
    uint32_t crossPrice;
    uint64_t matchNum;
    char crossType;
};

#pragma pack(pop)

} // namespace ll::itch50
