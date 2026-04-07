#include "BPlusTree.h"

#include <cstring>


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