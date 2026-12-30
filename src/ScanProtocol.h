#pragma once
// Fixed-size, local process messages only. The input section is read-only in
// the child and contains the flattened crop, never the whole session.
enum { SCAN_REDACT=1,SCAN_QR,SCAN_REVIEW,SCAN_TEXT };
enum { SCAN_WAITING=0,SCAN_DONE,SCAN_NONE,SCAN_FAILED,SCAN_MANY,SCAN_LANGUAGE,SCAN_BLOCKED,SCAN_UNSUPPORTED };
enum { SCAN_MASKS=256,SCAN_CODES=16,SCAN_PAYLOAD=8897,SCAN_LIMIT=67108864 };
typedef struct {
    RECT bounds;
    WCHAR text[SCAN_PAYLOAD];
} ScanCode;
typedef struct {
    DWORD status,count;
    union { RECT masks[SCAN_MASKS];ScanCode codes[SCAN_CODES];WCHAR text[131072]; };
} ScanReply;
typedef struct {
    HANDLE frame;
    HANDLE reply;
    DWORD kind,width,height;
    OcrRequest style;
} ScanRequest;
