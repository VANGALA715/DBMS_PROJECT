#include "BlockBuffer.h"
#include <cstring>
#include <cstdint>

/* =======================
   BlockBuffer Constructors
   ======================= */

BlockBuffer::BlockBuffer(int blockNum) {
    this->blockNum = blockNum;
}

// *** BUG FIX: The original code mapped 'L' and 'I' to UNUSED_BLK.
// This broke ALL B+ tree block allocation. Now correctly maps all three types.
BlockBuffer::BlockBuffer(char blockType) {
    int blkType;
    if (blockType == 'R')
        blkType = REC;
    else if (blockType == 'L')
        blkType = IND_LEAF;
    else if (blockType == 'I')
        blkType = IND_INTERNAL;
    else
        blkType = UNUSED_BLK;

    int ret = getFreeBlock(blkType);
    this->blockNum = ret;   // may contain error code like E_DISKFULL
}

/* =======================
   RecBuffer Constructors
   ======================= */

RecBuffer::RecBuffer() : BlockBuffer('R') {}

RecBuffer::RecBuffer(int blockNum) : BlockBuffer(blockNum) {}

int BlockBuffer::getBlockNum() {
    return this->blockNum;
}

/* =======================
   HEADER FUNCTIONS
   ======================= */

int BlockBuffer::getHeader(HeadInfo *head) {
    unsigned char *bufferPtr;
    int ret = loadBlockAndGetBufferPtr(&bufferPtr);
    if (ret != SUCCESS)
        return ret;

    HeadInfo *bufferHeader = (HeadInfo *)bufferPtr;

    head->blockType  = bufferHeader->blockType;
    head->pblock     = bufferHeader->pblock;
    head->lblock     = bufferHeader->lblock;
    head->rblock     = bufferHeader->rblock;
    head->numEntries = bufferHeader->numEntries;
    head->numAttrs   = bufferHeader->numAttrs;
    head->numSlots   = bufferHeader->numSlots;

    return SUCCESS;
}

int BlockBuffer::setHeader(HeadInfo *head) {
    unsigned char *bufferPtr;
    int ret = loadBlockAndGetBufferPtr(&bufferPtr);
    if (ret != SUCCESS)
        return ret;

    HeadInfo *bufferHeader = (HeadInfo *)bufferPtr;

    bufferHeader->blockType  = head->blockType;
    bufferHeader->pblock     = head->pblock;
    bufferHeader->lblock     = head->lblock;
    bufferHeader->rblock     = head->rblock;
    bufferHeader->numEntries = head->numEntries;
    bufferHeader->numAttrs   = head->numAttrs;
    bufferHeader->numSlots   = head->numSlots;

    return StaticBuffer::setDirtyBit(this->blockNum);
}

/* =======================
   RECORD FUNCTIONS
   ======================= */

int RecBuffer::getRecord(Attribute *rec, int slotNum) {

    HeadInfo head;
    int ret = getHeader(&head);
    if (ret != SUCCESS)
        return ret;

    if (slotNum < 0 || slotNum >= head.numSlots)
        return E_OUTOFBOUND;

    unsigned char *bufferPtr;
    ret = loadBlockAndGetBufferPtr(&bufferPtr);
    if (ret != SUCCESS)
        return ret;

    int recordSize = head.numAttrs * sizeof(Attribute);

    unsigned char *recordPtr =
        bufferPtr + HEADER_SIZE + head.numSlots + (slotNum * recordSize);

    memcpy(rec, recordPtr, recordSize);

    return SUCCESS;
}

int RecBuffer::setRecord(Attribute *rec, int slotNum) {

    HeadInfo head;
    int ret = getHeader(&head);
    if (ret != SUCCESS)
        return ret;

    if (slotNum < 0 || slotNum >= head.numSlots)
        return E_OUTOFBOUND;

    unsigned char *bufferPtr;
    ret = loadBlockAndGetBufferPtr(&bufferPtr);
    if (ret != SUCCESS)
        return ret;

    int recordSize = head.numAttrs * sizeof(Attribute);

    unsigned char *recordPtr =
        bufferPtr + HEADER_SIZE + head.numSlots + (slotNum * recordSize);

    memcpy(recordPtr, rec, recordSize);

    return StaticBuffer::setDirtyBit(this->blockNum);
}

/* =======================
   SLOT MAP
   ======================= */

int RecBuffer::getSlotMap(unsigned char *slotMap) {

    unsigned char *bufferPtr;
    int ret = loadBlockAndGetBufferPtr(&bufferPtr);
    if (ret != SUCCESS)
        return ret;

    HeadInfo head;
    getHeader(&head);

    memcpy(slotMap, bufferPtr + HEADER_SIZE, head.numSlots);

    return SUCCESS;
}

int RecBuffer::setSlotMap(unsigned char *slotMap) {

    unsigned char *bufferPtr;
    int ret = loadBlockAndGetBufferPtr(&bufferPtr);
    if (ret != SUCCESS)
        return ret;

    HeadInfo head;
    getHeader(&head);

    memcpy(bufferPtr + HEADER_SIZE, slotMap, head.numSlots);

    return StaticBuffer::setDirtyBit(this->blockNum);
}

/* =======================
   BLOCK TYPE
   ======================= */

int BlockBuffer::setBlockType(int blockType) {

    unsigned char *bufferPtr;
    int ret = loadBlockAndGetBufferPtr(&bufferPtr);
    if (ret != SUCCESS)
        return ret;

    HeadInfo *bufferHeader = (HeadInfo *)bufferPtr;
    bufferHeader->blockType = blockType;

    StaticBuffer::blockAllocMap[this->blockNum] = blockType;

    return StaticBuffer::setDirtyBit(this->blockNum);
}

/* =======================
   FREE BLOCK ALLOCATION
   ======================= */

int BlockBuffer::getFreeBlock(int blockType) {

    int freeBlock = -1;

    for (int i = 0; i < DISK_BLOCKS; i++) {
        if (StaticBuffer::blockAllocMap[i] == UNUSED_BLK) {
            freeBlock = i;
            break;
        }
    }

    if (freeBlock == -1)
        return E_DISKFULL;

    this->blockNum = freeBlock;

    int bufferNum = StaticBuffer::getFreeBuffer(freeBlock);
    if (bufferNum < 0)
        return bufferNum;

    HeadInfo head;
    head.blockType  = blockType;
    head.pblock     = -1;
    head.lblock     = -1;
    head.rblock     = -1;
    head.numEntries = 0;
    head.numAttrs   = 0;
    head.numSlots   = 0;

    setHeader(&head);
    setBlockType(blockType);

    return freeBlock;
}

/* =======================
   BUFFER LOADING
   ======================= */

int BlockBuffer::loadBlockAndGetBufferPtr(unsigned char **buffPtr) {

    int bufferNum = StaticBuffer::getBufferNum(this->blockNum);

    if (bufferNum == E_BLOCKNOTINBUFFER) {

        bufferNum = StaticBuffer::getFreeBuffer(this->blockNum);
        if (bufferNum < 0)
            return bufferNum;

        Disk::readBlock(StaticBuffer::blocks[bufferNum], this->blockNum);
    }

    *buffPtr = StaticBuffer::blocks[bufferNum];
    return SUCCESS;
}

void BlockBuffer::releaseBlock()
{
    if (this->blockNum == INVALID_BLOCKNUM)
        return;

    if (StaticBuffer::blockAllocMap[this->blockNum] == UNUSED_BLK)
        return;

    int bufferNum = StaticBuffer::getBufferNum(this->blockNum);

    if (bufferNum != E_BLOCKNOTINBUFFER &&
        bufferNum != E_OUTOFBOUND)
    {
        StaticBuffer::metainfo[bufferNum].free = true;
    }

    StaticBuffer::blockAllocMap[this->blockNum] = UNUSED_BLK;

    this->blockNum = INVALID_BLOCKNUM;
}

// IndBuffer constructors
IndBuffer::IndBuffer(char blockType) : BlockBuffer(blockType){}
IndBuffer::IndBuffer(int blockNum) : BlockBuffer(blockNum){}

IndInternal::IndInternal() : IndBuffer('I'){}
IndInternal::IndInternal(int blockNum) : IndBuffer(blockNum){}

IndLeaf::IndLeaf() : IndBuffer('L'){}
IndLeaf::IndLeaf(int blockNum) : IndBuffer(blockNum){}

/* =======================
   IndInternal getEntry / setEntry
   ======================= */

int IndInternal::getEntry(void *ptr, int indexNum) {

    if (indexNum < 0 || indexNum >= MAX_KEYS_INTERNAL) {
        return E_OUTOFBOUND;
    }

    unsigned char *bufferPtr;
    int ret = loadBlockAndGetBufferPtr(&bufferPtr);
    if (ret != SUCCESS)
        return ret;

    struct InternalEntry *internalEntry = (struct InternalEntry *)ptr;

    unsigned char *entryPtr = bufferPtr + HEADER_SIZE + (indexNum * 20);

    memcpy(&(internalEntry->lChild),  entryPtr,      sizeof(int32_t));
    memcpy(&(internalEntry->attrVal), entryPtr + 4,  sizeof(Attribute));
    memcpy(&(internalEntry->rChild),  entryPtr + 20, sizeof(int32_t));

    return SUCCESS;
}

int IndInternal::setEntry(void *ptr, int indexNum) {
    if (indexNum < 0 || indexNum >= MAX_KEYS_INTERNAL)
        return E_OUTOFBOUND;

    unsigned char *bufferPtr;
    int ret = loadBlockAndGetBufferPtr(&bufferPtr);
    if (ret != SUCCESS)
        return ret;

    struct InternalEntry *internalEntry = (struct InternalEntry *)ptr;

    unsigned char *entryPtr = bufferPtr + HEADER_SIZE + (indexNum * 20);

    memcpy(entryPtr,      &(internalEntry->lChild),  4);
    memcpy(entryPtr + 4,  &(internalEntry->attrVal), ATTR_SIZE);
    memcpy(entryPtr + 20, &(internalEntry->rChild),  4);

    ret = StaticBuffer::setDirtyBit(this->blockNum);
    if (ret != SUCCESS)
        return ret;

    return SUCCESS;
}

/* =======================
   IndLeaf getEntry / setEntry
   ======================= */

int IndLeaf::getEntry(void *ptr, int indexNum) {

    if (indexNum < 0 || indexNum >= MAX_KEYS_LEAF) {
        return E_OUTOFBOUND;
    }

    unsigned char *bufferPtr;
    int ret = loadBlockAndGetBufferPtr(&bufferPtr);
    if (ret != SUCCESS)
        return ret;

    unsigned char *entryPtr =
        bufferPtr + HEADER_SIZE + (indexNum * LEAF_ENTRY_SIZE);

    memcpy((struct Index *)ptr, entryPtr, LEAF_ENTRY_SIZE);

    return SUCCESS;
}

int IndLeaf::setEntry(void *ptr, int indexNum) {
    if (indexNum < 0 || indexNum >= MAX_KEYS_LEAF)
        return E_OUTOFBOUND;

    unsigned char *bufferPtr;
    int ret = loadBlockAndGetBufferPtr(&bufferPtr);
    if (ret != SUCCESS)
        return ret;

    unsigned char *entryPtr = bufferPtr + HEADER_SIZE + (indexNum * LEAF_ENTRY_SIZE);
    memcpy(entryPtr, (struct Index *)ptr, LEAF_ENTRY_SIZE);

    ret = StaticBuffer::setDirtyBit(this->blockNum);
    if (ret != SUCCESS)
        return ret;

    return SUCCESS;
}
