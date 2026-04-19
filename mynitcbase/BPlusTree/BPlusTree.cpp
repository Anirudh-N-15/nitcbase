#include "BPlusTree.h"

#include <cstring>
#include <stdio.h>


RecId BPlusTree::bPlusSearch(int relId, char attrName[ATTR_SIZE], Attribute attrVal, int op) {
    IndexId searchIndex;
    int ret = AttrCacheTable::getSearchIndex(relId,attrName,&searchIndex);

    AttrCatEntry attrCatEntry ;
    AttrCacheTable::getAttrCatEntry(relId,attrName,&attrCatEntry);

    int block,index ;

    if(searchIndex.block == -1 && searchIndex.index == -1) {
        block = attrCatEntry.rootBlock ;
        index = 0 ;

        if(block == -1) {
            return RecId{-1,-1} ;
        }

    } else {
        block = searchIndex.block ;
        index = searchIndex.index + 1 ;

        IndLeaf leaf(block) ;
        HeadInfo leafHead ;
        leaf.getHeader(&leafHead);

        if(index >= leafHead.numEntries) {
            block = leafHead.rblock ;
            index = 0 ;

            if(block == -1) {
                return RecId{-1,-1} ;
            }
        }
    }

    while(StaticBuffer::getStaticBlockType(block) == IND_INTERNAL) {
        IndInternal internalBlk(block);
        HeadInfo intHead ;

        internalBlk.getHeader(&intHead);

        InternalEntry intEntry ;

        if(op == NE || op == LT || op == LE) {
            internalBlk.getEntry(&intEntry,0);
            block = intEntry.lChild ;

        } else {
            bool found = false ;

            for(int i = 0; i < intHead.numEntries ; i++) {
                internalBlk.getEntry(&intEntry,i);

                globalCompare++ ;
                int cmpVal = compareAttrs(intEntry.attrVal, attrVal, attrCatEntry.attrType);

                if ((op == EQ || op == GE) && cmpVal >= 0) {
                    found = true;
                    break;
                } else if (op == GT && cmpVal > 0) {
                    found = true;
                    break;
                }
            }

            if(found) {
                block = intEntry.lChild ;
            } else {
                internalBlk.getEntry(&intEntry,intHead.numEntries - 1);
                block = intEntry.rChild ;
            }
        }
    }

    while(block != -1) {
        IndLeaf leafBlk(block);
        HeadInfo leafHead ;

        leafBlk.getHeader(&leafHead);

        Index leafEntry ;

        while(index < leafHead.numEntries) {

            leafBlk.getEntry(&leafEntry,index);

            globalCompare++ ;
            int cmpVal = compareAttrs(leafEntry.attrVal,attrVal,attrCatEntry.attrType);

            if ( (op == EQ && cmpVal == 0) || (op == LE && cmpVal <= 0) ||
                 (op == LT && cmpVal < 0)  || (op == GT && cmpVal > 0)  ||
                 (op == GE && cmpVal >= 0) || (op == NE && cmpVal != 0)) {
                    searchIndex.block = block ;
                    searchIndex.index = index ;
                    AttrCacheTable::setSearchIndex(relId,attrName,&searchIndex);
                    return RecId{leafEntry.block, leafEntry.slot};

            } else if((op == EQ || op == LE || op == LT) && cmpVal > 0) {
                return RecId{-1,-1} ;
            }

            index++ ;
        }

        if(op != NE) {
            break ;
        }

        block = leafHead.rblock ;
        index = 0;
    }
    return RecId{-1,-1} ;
}

int BPlusTree::bPlusCreate(int relId, char attrName[ATTR_SIZE]) {
    if(relId == RELCAT_RELID || relId == ATTRCAT_RELID) {
        return E_NOTPERMITTED ;
    }

    AttrCatEntry attrCatEntry ;
    int ret = AttrCacheTable::getAttrCatEntry(relId,attrName,&attrCatEntry);

    if(ret != SUCCESS) {
        return ret ;
    }

    if(attrCatEntry.rootBlock != -1) {
        return SUCCESS ;
    }

    IndLeaf rootBlockBuf;
    int rootBlock = rootBlockBuf.getBlockNum();
    
    if(rootBlock == E_DISKFULL) {
        return E_DISKFULL ;
    }

    attrCatEntry.rootBlock = rootBlock;
    AttrCacheTable::setAttrCatEntry(relId, attrName, &attrCatEntry);

    printf("In function BPlusTree::bPlusCreate where rootBlock = %d",rootBlock);

    RelCatEntry relCatEntry;
    RelCacheTable::getRelCatEntry(relId,&relCatEntry);

    int block = relCatEntry.firstBlk ;

    while(block != -1) {
        RecBuffer curBlockBuffer(block);

        int numSlots = relCatEntry.numSlotsPerBlk;
        int numAttrs = relCatEntry.numAttrs;

        unsigned char slotMap[numSlots];
        curBlockBuffer.getSlotMap(slotMap);

        // for all occupied slots of the block
        for(int slot=0; slot<numSlots; slot++) {
            if(slotMap[slot] == SLOT_OCCUPIED) {
        
            // get the record at slot
            Attribute record[numAttrs];
            curBlockBuffer.getRecord(record, slot);

            int attrOffset = attrCatEntry.offset;
            // prepare the input for bplusinsert function, and insert 
            RecId recId{block, slot};
            Attribute attrVal = record[attrOffset];
            int insertRes = BPlusTree::bPlusInsert(relId, attrName, attrVal, recId);

            if(insertRes == E_DISKFULL)
                return E_DISKFULL;
            }
        }
        HeadInfo curBlockHeader;
        curBlockBuffer.getHeader(&curBlockHeader);
        block = curBlockHeader.rblock;
    }
    return SUCCESS ;
}


int BPlusTree::bPlusDestroy(int rootBlockNum) {
    if(rootBlockNum < 0 || rootBlockNum >= DISK_BLOCKS) {
        return E_OUTOFBOUND ;
    }

    int type = StaticBuffer::getStaticBlockType(rootBlockNum) ;

    if(type == IND_LEAF) {
        IndLeaf leafBuffer(rootBlockNum) ;
        leafBuffer.releaseBlock() ;
        return SUCCESS ;

    } else if(type == IND_INTERNAL) {
        IndInternal internalBuffer(rootBlockNum) ;
        HeadInfo head; 
        internalBuffer.getHeader(&head) ;

        int numEntries = head.numEntries ;

        for(int i=0; i < numEntries; i++) {
            InternalEntry intEntry ;
            internalBuffer.getEntry(&intEntry,i);

            if(i == 0) BPlusTree::bPlusDestroy(intEntry.lChild) ;

            BPlusTree::bPlusDestroy(intEntry.rChild) ;
        }
        internalBuffer.releaseBlock() ;

        return SUCCESS ;
    } else {
        return E_INVALIDBLOCK ;
    }    
}

int BPlusTree::bPlusInsert(int relId, char attrName[ATTR_SIZE], Attribute attrVal, RecId recId) {
    AttrCatEntry attrCatEntry ;
    int ret = AttrCacheTable::getAttrCatEntry(relId,attrName,&attrCatEntry);

    if(ret != SUCCESS) {
        return ret ;
    }

    int blockNum = attrCatEntry.rootBlock ;
    if(blockNum == -1) {
        return E_NOINDEX ;
    }

    //printf("Just look at algo once again in BPlusTree::Insert\n");

    Index entry ;
    entry.attrVal = attrVal, entry.block = recId.block, entry.slot = recId.slot ;

    int leafBlockNum = BPlusTree::findLeafToInsert(blockNum,attrVal,attrCatEntry.attrType);

    ret = BPlusTree::insertIntoLeaf(relId,attrName,leafBlockNum,entry);

    if(ret == E_DISKFULL) {
        BPlusTree::bPlusDestroy(blockNum);
        attrCatEntry.rootBlock = -1; 
        AttrCacheTable::setAttrCatEntry(relId,attrName,&attrCatEntry);

        return E_DISKFULL ;
    }
    return SUCCESS ;
}


int BPlusTree::findLeafToInsert(int rootBlock, Attribute attrVal, int attrType) {
    int blockNum = rootBlock ;

    while(StaticBuffer::getStaticBlockType(blockNum) != IND_LEAF) {
        IndInternal intBuffer(blockNum);
        HeadInfo intHeader ;
        intBuffer.getHeader(&intHeader);

        int foundIndex = -1 ;
        for(int index = 0; index < intHeader.numEntries; index++) {
            InternalEntry intEntry;
            intBuffer.getEntry(&intEntry, index);

            // find the first entry whose value >= value to be inserted
            if(compareAttrs(intEntry.attrVal, attrVal, attrType) > 0) {
                foundIndex = index;
                break;
            }
        }

        // if all internal values are smaller than given value, move to righmost child
        if(foundIndex == -1) {
            InternalEntry intEntry;
            intBuffer.getEntry(&intEntry, intHeader.numEntries-1);
            blockNum = intEntry.rChild;
        }

        // else move to left of the found entry
        else {
            InternalEntry intEntry;
            intBuffer.getEntry(&intEntry, foundIndex);
            blockNum = intEntry.lChild;
        }
    }
    return blockNum ;
}

int BPlusTree::insertIntoLeaf(int relId, char attrName[ATTR_SIZE], int blockNum, Index indexEntry) {
    // get the attribute cache entry corresponding to attrName
    AttrCatEntry attrCatEntry ;
    AttrCacheTable::getAttrCatEntry(relId,attrName,&attrCatEntry);
    int attrType = attrCatEntry.attrType ;

    IndLeaf leafBuffer(blockNum);

    HeadInfo leafHeader ;
    leafBuffer.getHeader(&leafHeader);

    Index indices[leafHeader.numEntries + 1];

    // insert all indexes in the leaf to an array
    for(int i = 0; i < leafHeader.numEntries; i++) {
        Index curEntry;
        leafBuffer.getEntry(&curEntry, i);
        indices[i] = curEntry;
    }


    int arrayInsertIndex;
    for(arrayInsertIndex = leafHeader.numEntries - 1; arrayInsertIndex >= 0; arrayInsertIndex--) {
        if(compareAttrs(indices[arrayInsertIndex].attrVal, indexEntry.attrVal, attrType) > 0) {
            indices[arrayInsertIndex + 1] = indices[arrayInsertIndex];
        } else {
            break;
        }
    }
    arrayInsertIndex += 1;
    indices[arrayInsertIndex] = indexEntry;

    // if leaf was not full before insertion, hence we can directly copy the array to the leaf
    if(leafHeader.numEntries != MAX_KEYS_LEAF) {
        leafHeader.numEntries += 1;
        leafBuffer.setHeader(&leafHeader);

        for(int i=0; i<leafHeader.numEntries; i++)
            leafBuffer.setEntry(&indices[i], i);
    
        return SUCCESS;
    }

    // else if it was already full before insertion
  
    // split the current block and create a new right leaf block
    int newRightLeafNum = splitLeaf(blockNum, indices);
    if(newRightLeafNum == E_DISKFULL)
        return E_DISKFULL;

    InternalEntry entryToParent;
    entryToParent.attrVal = indices[MIDDLE_INDEX_LEAF].attrVal;
    entryToParent.lChild = blockNum;
    entryToParent.rChild = newRightLeafNum;

    int retVal;
    // if current leaf was not the root node
    if(leafHeader.pblock != -1) {
        retVal = insertIntoInternal(relId, attrName, leafHeader.pblock, entryToParent);
    }
    // the leaf was the root node
    else
        retVal = createNewRoot(relId, attrName, entryToParent.attrVal, blockNum, newRightLeafNum);

    if(retVal == E_DISKFULL)
        return E_DISKFULL;

    return SUCCESS;
}

int BPlusTree::splitLeaf(int leafBlockNum, Index indices[]) {
    IndLeaf leftLeaf(leafBlockNum);
    IndLeaf rightLeaf;
  
    int leftLeafNum = leftLeaf.getBlockNum();
    int rightLeafNum = rightLeaf.getBlockNum();

    if(rightLeafNum == E_DISKFULL)
        return E_DISKFULL;

    HeadInfo leftBlkHeader, rightBlkHeader ;

    leftLeaf.getHeader(&leftBlkHeader);
    rightLeaf.getHeader(&rightBlkHeader);

    // set the header of right leaf
    rightBlkHeader.numEntries = (MAX_KEYS_LEAF + 1)/2;
    rightBlkHeader.pblock = leftBlkHeader.pblock;
    rightBlkHeader.lblock = leftLeafNum;
    rightBlkHeader.rblock = leftBlkHeader.rblock;
    rightLeaf.setHeader(&rightBlkHeader);

    if(leftBlkHeader.rblock != -1) {  // leftBlkHeader.rblock holds the OLD right neighbor
        IndLeaf oldRightNeighbor(leftBlkHeader.rblock);
        HeadInfo oldRightHead;
        oldRightNeighbor.getHeader(&oldRightHead);
        oldRightHead.lblock = rightLeafNum;
        oldRightNeighbor.setHeader(&oldRightHead);
    }

    // set the header of left leaf
    leftBlkHeader.numEntries = (MAX_KEYS_LEAF+1)/2;
    leftBlkHeader.rblock = rightLeafNum;
    leftLeaf.setHeader(&leftBlkHeader);

    // set the entries of left leaf
    for(int i=0; i<32; i++) {
        leftLeaf.setEntry(&indices[i], i);
    }
    // set entries of right leaf
    for(int i=32; i<64; i++){
        rightLeaf.setEntry(&indices[i], i-32);
    }

    return rightLeafNum;
}

int BPlusTree::insertIntoInternal(int relId, char attrName[ATTR_SIZE], int intBlockNum, InternalEntry intEntry) {
    AttrCatEntry attrCatEntry;
    AttrCacheTable::getAttrCatEntry(relId, attrName, &attrCatEntry);
    int attrType = attrCatEntry.attrType;

    IndInternal intBuffer(intBlockNum);
    HeadInfo intHeader;
    intBuffer.getHeader(&intHeader);

    // insert all indexes in the internal block to an array
    InternalEntry intEntries[intHeader.numEntries + 1];
    for(int i=0; i < intHeader.numEntries; i++) {
        InternalEntry curEntry;
        intBuffer.getEntry(&curEntry, i);
        intEntries[i] = curEntry;
    }

    // find the right spot to insert intEntry such that the array remains sorted
    int arrayInsertIndex;
    for(arrayInsertIndex = intHeader.numEntries - 1; arrayInsertIndex >= 0; arrayInsertIndex--) {
        if(compareAttrs(intEntries[arrayInsertIndex].attrVal, intEntry.attrVal, attrType) > 0) {
            intEntries[arrayInsertIndex + 1] = intEntries[arrayInsertIndex];
        } else {
            break;
        }
    }

    arrayInsertIndex++ ;
    intEntries[arrayInsertIndex] = intEntry;

    // change the lchild and rchild of neighbouring entries
    if(arrayInsertIndex < intHeader.numEntries){
        intEntries[arrayInsertIndex+1].lChild = intEntry.rChild;
    }
    if(arrayInsertIndex > 0) {
        intEntries[arrayInsertIndex-1].rChild = intEntry.lChild;
    }

    // if internal node wasnt full before we added the new entry
    if(intHeader.numEntries != MAX_KEYS_INTERNAL) {
        intHeader.numEntries += 1;
        intBuffer.setHeader(&intHeader);
    
        for(int i=0; i<intHeader.numEntries; i++) {
            intBuffer.setEntry(&intEntries[i], i);
        }
        return SUCCESS;
    }

    // else if it was full already

    // split the internal node to 2
    int newRightInternal = splitInternal(intBlockNum, intEntries);

    if(newRightInternal == E_DISKFULL) {
        bPlusDestroy(intEntry.rChild);
        return E_DISKFULL;
    }

    // create a new entry for the parent
    InternalEntry intEntryToParent;
    intEntryToParent.attrVal = intEntries[MIDDLE_INDEX_INTERNAL].attrVal;
    intEntryToParent.lChild = intBlockNum;
    intEntryToParent.rChild = newRightInternal;

    int insertRes;
    if(intHeader.pblock != -1) {
        insertRes = insertIntoInternal(relId, attrName, intHeader.pblock, intEntryToParent);
    }else {
        insertRes = createNewRoot(relId, attrName, intEntryToParent.attrVal, intBlockNum, newRightInternal);
    }

    if(insertRes != SUCCESS) {
        return insertRes;
    }
    return SUCCESS;
}

int BPlusTree::splitInternal(int intBlockNum, InternalEntry internalEntries[]) {
    IndInternal rightInternal;
    IndInternal leftInternal(intBlockNum);

    int rightBlockNum = rightInternal.getBlockNum();
    int leftBlockNum = leftInternal.getBlockNum();

    if(rightBlockNum == E_DISKFULL){
        return E_DISKFULL;
    }

    HeadInfo leftHead, rightHead;
    leftInternal.getHeader(&leftHead);
    rightInternal.getHeader(&rightHead);

    // set headers of left and right blocks
    rightHead.numEntries = (MAX_KEYS_INTERNAL)/2;
    rightHead.pblock = leftHead.pblock;
    rightInternal.setHeader(&rightHead);
  
    leftHead.numEntries = (MAX_KEYS_INTERNAL)/2;
    leftInternal.setHeader(&leftHead);

    for(int i = 0; i < 50; i++) {
        leftInternal.setEntry(&internalEntries[i], i);
    }
    for(int i=51; i < 101; i++) {
        rightInternal.setEntry(&internalEntries[i], i-51);
    }

    int type  = StaticBuffer::getStaticBlockType(intBlockNum) ;

    for(int i = 51 ; i < 101; i++) {
        if(i == 51) {
            BlockBuffer childBuffer(internalEntries[i].lChild) ;
            HeadInfo head;
            childBuffer.getHeader(&head);
            head.pblock = rightBlockNum ;
            childBuffer.setHeader(&head);
        }
        BlockBuffer childBuffer(internalEntries[i].rChild);
        HeadInfo head;
        childBuffer.getHeader(&head);
        head.pblock = rightBlockNum;
        childBuffer.setHeader(&head);
    }
    return rightBlockNum ;
}

int BPlusTree::createNewRoot(int relId, char attrName[ATTR_SIZE], Attribute attrVal, int lChild, int rChild) {
    AttrCatEntry attrCatEntry ;
    AttrCacheTable::getAttrCatEntry(relId,attrName,&attrCatEntry);

    IndInternal newRootBlock;
    int rootNum = newRootBlock.getBlockNum();

    if(rootNum == E_DISKFULL) {
        bPlusDestroy(rChild);
        return E_DISKFULL ;
    }

    HeadInfo rootHead;
    newRootBlock.getHeader(&rootHead);
    rootHead.numEntries = 1;
    newRootBlock.setHeader(&rootHead);

    InternalEntry newEntry;
    newEntry.lChild = lChild, newEntry.rChild = rChild, newEntry.attrVal = attrVal;
    newRootBlock.setEntry(&newEntry, 0);

    // set the parent of lchild and rchild to current new root block
    BlockBuffer lChildBuffer(lChild);
    HeadInfo lChildHead;
    lChildBuffer.getHeader(&lChildHead);
    lChildHead.pblock = rootNum;
    lChildBuffer.setHeader(&lChildHead);

    BlockBuffer rChildBuffer(rChild);
    HeadInfo rChildHead;
    rChildBuffer.getHeader(&rChildHead);
    rChildHead.pblock = rootNum;
    rChildBuffer.setHeader(&rChildHead);

    attrCatEntry.rootBlock = rootNum ;
    AttrCacheTable::setAttrCatEntry(relId,attrName,&attrCatEntry);

    return SUCCESS ;
}