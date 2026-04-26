#include "StaticBuffer.h"
// the declarations for this class can be found at "StaticBuffer.h"

unsigned char StaticBuffer::blocks[BUFFER_CAPACITY][BLOCK_SIZE];
struct BufferMetaInfo StaticBuffer::metainfo[BUFFER_CAPACITY];
unsigned char StaticBuffer::blockAllocMap[DISK_BLOCKS];

StaticBuffer::StaticBuffer() {

        for (int i = 0; i < 4; i++) {
        Disk::readBlock(
            blockAllocMap + (i * BLOCK_SIZE),  // destination in memory
            i                                   // disk block number
        );
    }

    for (int bufferIndex = 0; bufferIndex < BUFFER_CAPACITY; bufferIndex++) {
        metainfo[bufferIndex].free = true;
        metainfo[bufferIndex].dirty = false;
        metainfo[bufferIndex].timeStamp = -1;
        metainfo[bufferIndex].blockNum = -1;
    }
}

// write back all modified blocks on system exit
StaticBuffer::~StaticBuffer() {

        for (int i = 0; i < 4; i++) {
        Disk::writeBlock(
            blockAllocMap + (i * BLOCK_SIZE),  // source from memory
            i                                   // disk block number
        );
    }

    for (int bufferIndex = 0; bufferIndex < BUFFER_CAPACITY; bufferIndex++) {
        if (metainfo[bufferIndex].free == false &&
            metainfo[bufferIndex].dirty == true) {

            Disk::writeBlock(
                blocks[bufferIndex],                 //unsigned char*
                metainfo[bufferIndex].blockNum       //int
            );
        }
    }
}

int StaticBuffer::getBufferNum(int blockNum) {
  // Check if blockNum is valid (between zero and DISK_BLOCKS)
  // and return E_OUTOFBOUND if not valid.
if (blockNum < 0 || blockNum >= DISK_BLOCKS) {
    return E_OUTOFBOUND;
  }
  // find and return the bufferIndex which corresponds to blockNum (check metainfo)
  for(int i=0;i<BUFFER_CAPACITY;i++){
    if(metainfo[i].blockNum==blockNum)
    return i;
  }
  // if block is not in the buffer
  return E_BLOCKNOTINBUFFER;
}

int StaticBuffer::getFreeBuffer(int blockNum) {

    if (blockNum < 0 || blockNum >= DISK_BLOCKS)
        return E_OUTOFBOUND;

    // Increase timeStamp of occupied buffers
    for (int i = 0; i < BUFFER_CAPACITY; i++) {
        if (metainfo[i].free == false)
            metainfo[i].timeStamp++;
    }

    int bufferNum = -1;

    // Check for free buffer
    for (int i = 0; i < BUFFER_CAPACITY; i++) {
        if (metainfo[i].free == true) {
            bufferNum = i;
            break;
        }
    }

    // No free buffer → LRU replacement
    if (bufferNum == -1) {
        int maxTimeStamp = -1;

        for (int i = 0; i < BUFFER_CAPACITY; i++) {
            if (metainfo[i].timeStamp > maxTimeStamp) {
                maxTimeStamp = metainfo[i].timeStamp;
                bufferNum = i;
            }
        }

        if (metainfo[bufferNum].dirty == true) {
            Disk::writeBlock(
                blocks[bufferNum],
                metainfo[bufferNum].blockNum
            );
        }
    }

    // Update meta info
    metainfo[bufferNum].free = false;
    metainfo[bufferNum].dirty = false;
    metainfo[bufferNum].blockNum = blockNum;
    metainfo[bufferNum].timeStamp = 0;

    return bufferNum;
}

int StaticBuffer::setDirtyBit(int blockNum) {

    // Find buffer number corresponding to blockNum
    int bufferNum = getBufferNum(blockNum);

    // Propagate error codes
    if (bufferNum == E_BLOCKNOTINBUFFER) {
        return E_BLOCKNOTINBUFFER;
    }

    if (bufferNum == E_OUTOFBOUND) {
        return E_OUTOFBOUND;
    }

    // Valid buffer number → set dirty bit
    metainfo[bufferNum].dirty = true;

    return SUCCESS;
}

int StaticBuffer::getStaticBlockType(int blockNum) {

    // Check bounds
    if (blockNum < 0 || blockNum >= DISK_BLOCKS) {
        return E_OUTOFBOUND;
    }

    //Return block type
    return (int) blockAllocMap[blockNum];
}
// #include "StaticBuffer.h"
// // the declarations for this class can be found at "StaticBuffer.h"

// unsigned char StaticBuffer::blocks[BUFFER_CAPACITY][BLOCK_SIZE];
// struct BufferMetaInfo StaticBuffer::metainfo[BUFFER_CAPACITY];
// unsigned char StaticBuffer::blockAllocMap[DISK_BLOCKS];

// StaticBuffer::StaticBuffer() {

//         for (int i = 0; i < 4; i++) {
//         Disk::readBlock(
//             blockAllocMap + (i * BLOCK_SIZE),  // destination in memory
//             i                                   // disk block number
//         );
//     }

//     for (int bufferIndex = 0; bufferIndex < BUFFER_CAPACITY; bufferIndex++) {
//         metainfo[bufferIndex].free = true;
//         metainfo[bufferIndex].dirty = false;
//         metainfo[bufferIndex].timeStamp = -1;
//         metainfo[bufferIndex].blockNum = -1;
//     }
// }

// // write back all modified blocks on system exit
// StaticBuffer::~StaticBuffer() {

//         for (int i = 0; i < 4; i++) {
//         Disk::writeBlock(
//             blockAllocMap + (i * BLOCK_SIZE),  // source from memory
//             i                                   // disk block number
//         );
//     }

//     for (int bufferIndex = 0; bufferIndex < BUFFER_CAPACITY; bufferIndex++) {
//         if (metainfo[bufferIndex].free == false &&
//             metainfo[bufferIndex].dirty == true) {

//             Disk::writeBlock(
//                 blocks[bufferIndex],                 // unsigned char*
//                 metainfo[bufferIndex].blockNum       // int
//             );
//         }
//     }
// }

// int StaticBuffer::getBufferNum(int blockNum) {
//   // Check if blockNum is valid (between zero and DISK_BLOCKS)
//   // and return E_OUTOFBOUND if not valid.
// if (blockNum < 0 || blockNum >= DISK_BLOCKS) {
//     return E_OUTOFBOUND;
//   }
//   // find and return the bufferIndex which corresponds to blockNum (check metainfo)
//   for(int i=0;i<BUFFER_CAPACITY;i++){
//     if(metainfo[i].blockNum==blockNum)
//     return i;
//   }
//   // if block is not in the buffer
//   return E_BLOCKNOTINBUFFER;
// }

// int StaticBuffer::getFreeBuffer(int blockNum) {

//     if (blockNum < 0 || blockNum >= DISK_BLOCKS)
//         return E_OUTOFBOUND;

//     // Increase timeStamp of occupied buffers
//     for (int i = 0; i < BUFFER_CAPACITY; i++) {
//         if (metainfo[i].free == false)
//             metainfo[i].timeStamp++;
//     }

//     int bufferNum = -1;

//     // Check for free buffer
//     for (int i = 0; i < BUFFER_CAPACITY; i++) {
//         if (metainfo[i].free == true) {
//             bufferNum = i;
//             break;
//         }
//     }

//     // No free buffer → LRU replacement
//     if (bufferNum == -1) {
//         int maxTimeStamp = -1;

//         for (int i = 0; i < BUFFER_CAPACITY; i++) {
//             if (metainfo[i].timeStamp > maxTimeStamp) {
//                 maxTimeStamp = metainfo[i].timeStamp;
//                 bufferNum = i;
//             }
//         }

//         if (metainfo[bufferNum].dirty == true) {
//             Disk::writeBlock(
//                 blocks[bufferNum],
//                 metainfo[bufferNum].blockNum
//             );
//         }
//     }

//     // Update meta info
//     metainfo[bufferNum].free = false;
//     metainfo[bufferNum].dirty = false;
//     metainfo[bufferNum].blockNum = blockNum;
//     metainfo[bufferNum].timeStamp = 0;

//     return bufferNum;
// }

// int StaticBuffer::setDirtyBit(int blockNum) {

//     // Find buffer number corresponding to blockNum
//     int bufferNum = getBufferNum(blockNum);

//     // Propagate error codes
//     if (bufferNum == E_BLOCKNOTINBUFFER) {
//         return E_BLOCKNOTINBUFFER;
//     }

//     if (bufferNum == E_OUTOFBOUND) {
//         return E_OUTOFBOUND;
//     }

//     // Valid buffer number-> set dirty bit
//     metainfo[bufferNum].dirty = true;

//     return SUCCESS;
// }
// // Stage 10
// int StaticBuffer::getStaticBlockType(int blockNum)
// {
//     // Check valid block number (block 0 is usually invalid/reserved)
//     if (blockNum <= 0 || blockNum >= DISK_BLOCKS) {
//         return E_OUTOFBOUND;
//     }

//     // Return block type from block allocation map
//     return (int) blockAllocMap[blockNum];
// }
// // #include "StaticBuffer.h"
// // unsigned char StaticBuffer::blockAllocMap[DISK_BLOCKS];
// // unsigned char StaticBuffer::blocks[BUFFER_CAPACITY][BLOCK_SIZE];
// // struct BufferMetaInfo StaticBuffer::metainfo[BUFFER_CAPACITY];
// // StaticBuffer::StaticBuffer()
// // {
// //     // copy blockAllocMap blocks from disk to buffer (using readblock() of disk)
// //   // blocks 0 to 3
// //   unsigned char buffer[BLOCK_SIZE];
// //     for(int i=0; i<4; i++)
// //     {
// //     Disk::readBlock(buffer,i);
// //      for(int j=0; j< BLOCK_SIZE; j++)
// //      {
// //         blockAllocMap[i*BLOCK_SIZE + j] = buffer[j];
// //      }
// //     }

// //     for (int i = 0; i < BUFFER_CAPACITY; i++) 
// //     {
// //         metainfo[i].free = true; // i --> bufferIndex
// //         metainfo[i].dirty = false;
// //         metainfo[i].timeStamp = -1;
// //         metainfo[i].blockNum = -1;
// //     }
// // }

// // StaticBuffer::~StaticBuffer() {
// //      unsigned char temp[BLOCK_SIZE];
// //     for(int i=0; i<4; i++)
// //     {
// //         for(int j=0; j < BLOCK_SIZE ; j++)
// //         {
// //             temp[j] = blockAllocMap[i*BLOCK_SIZE + j];
// //         }
// //         Disk::writeBlock(temp,i);
// //     }
// //      for (int i = 0; i < BUFFER_CAPACITY; i++)
// //     {
// //         if (!metainfo[i].free && metainfo[i].dirty)
// //         {
// //             Disk::writeBlock(blocks[i], metainfo[i].blockNum);
// //             metainfo[i].dirty = false;
// //         }
// //     }
// // }

// // int StaticBuffer::getBufferNum(int blockNum)
// // {
// //     if (blockNum < 0 || blockNum >= DISK_BLOCKS) {
// //         return E_OUTOFBOUND;
// //     }

// //     for (int bufferIndex = 0; bufferIndex < BUFFER_CAPACITY; bufferIndex++)   
// //     {
// //         if (!metainfo[bufferIndex].free &&
// //             metainfo[bufferIndex].blockNum == blockNum) {
// //             return bufferIndex;
// //         }
// //     }

// //     return E_BLOCKNOTINBUFFER;
// // }

// // int StaticBuffer::getFreeBuffer(int blockNum){
// //     if(blockNum < 0 || blockNum >= DISK_BLOCKS)
// //     {
// //         return E_OUTOFBOUND;
// //     }

// //     for(int i=0; i < BUFFER_CAPACITY; i++)
// //     {
// //         if(metainfo[i].free == false)
// //         {
// //             metainfo[i].timeStamp++;
// //         }
// //     }
// //     int bufferNum = -1;
// //     for(int i=0; i < BUFFER_CAPACITY; i++)
// //     {
// //         if(metainfo[i].free == true)
// //         {
// //             bufferNum = i;
// //             break;
// //         }
// //     }
// //     if(bufferNum == -1)
// //     {
// //         int maxTime = -1;

// //         for(int i=0; i < BUFFER_CAPACITY; i++)
// //         {
// //             if(metainfo[i].timeStamp > maxTime)
// //             {
// //                 maxTime = metainfo[i].timeStamp;
// //                 bufferNum = i;
// //             }
// //         }

// //         if(metainfo[bufferNum].dirty == true)
// //         {
// //             Disk::writeBlock( blocks[bufferNum], metainfo[bufferNum].blockNum);
// //             metainfo[bufferNum].dirty = false;
// //         }
// //     }
// //     Disk::readBlock(blocks[bufferNum], blockNum);
    
// //      metainfo[bufferNum].free = false;
// //      metainfo[bufferNum].dirty = false;
// //      metainfo[bufferNum].blockNum = blockNum;
// //      metainfo[bufferNum].timeStamp = 0;

// //     return bufferNum;
// // }
// // int StaticBuffer::setDirtyBit(int blockNum)
// // {
// //     int bufferNum = getBufferNum(blockNum);
// //     if(bufferNum == E_BLOCKNOTINBUFFER)
// //         return E_BLOCKNOTINBUFFER;

// //     if (bufferNum == E_OUTOFBOUND)
// //      return E_OUTOFBOUND;
// //    else
// //     metainfo[bufferNum].dirty = true;

// //      return SUCCESS;
// // }
