#include "Algebra.h"

#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <iostream>

bool isNumber(char * str) {
    int len ;
    float ignore ;

    int ret = sscanf(str, "%f %n", &ignore, &len);
    return ret == 1 && len == (int)strlen(str);
}

// int Algebra::select(char srcRel[ATTR_SIZE], char targetRel[ATTR_SIZE], char attr[ATTR_SIZE], int op, char strVal[ATTR_SIZE]) {
//     int srcRelId = OpenRelTable::getRelId(srcRel) ;
//     if(srcRelId == E_RELNOTOPEN) {
//         return srcRelId ;
//     }

//     AttrCatEntry attrCatEntry;
//     int ret = AttrCacheTable::getAttrCatEntry(srcRelId,attr,&attrCatEntry);
//     if(ret != SUCCESS) {
//         return ret ;
//     }

//     int type =  attrCatEntry.attrType ;
//     Attribute attrVal;

//     if (type == NUMBER) {
//         if (isNumber(strVal)) {       
//             attrVal.nVal = atof(strVal);
//         } else {
//             return E_ATTRTYPEMISMATCH;
//         }
//     } else if (type == STRING) {
//         strcpy(attrVal.sVal, strVal);
//     }
//     RelCacheTable::resetSearchIndex(srcRelId);

//     RelCatEntry relCatEntry;
//     RelCacheTable::getRelCatEntry(srcRelId,&relCatEntry);

//     printf("|");
//     for (int i = 0; i < relCatEntry.numAttrs; ++i) {
//         AttrCatEntry attrCatEntry;
//         // get attrCatEntry at offset i using AttrCacheTable::getAttrCatEntry()
//         AttrCacheTable::getAttrCatEntry(srcRelId,i,&attrCatEntry);

//         printf(" %s |", attrCatEntry.attrName);
//     }
//     printf("\n");

//     int numAttrs = relCatEntry.numAttrs ;
//     HeadInfo head ;
    

//     while(true) {
//         RecId searchRes = BlockAccess::linearSearch(srcRelId, attr, attrVal, op);

//         if (searchRes.block != -1 && searchRes.slot != -1) {
            
//             Attribute record[numAttrs];
//             RecBuffer buff(searchRes.block);
//             buff.getRecord(record, searchRes.slot);

//             printf("|");
//             for (int i = 0; i < numAttrs; i++) {
//                 AttrCatEntry fieldAttrEntry;
//                 AttrCacheTable::getAttrCatEntry(srcRelId, i, &fieldAttrEntry);

//                 if (fieldAttrEntry.attrType == NUMBER) {
//                     printf(" %f |", record[i].nVal);
//                 } else {
//                     printf(" %s |", record[i].sVal);
//                 }
//             }
//             printf("\n");
//         } else {
//             break ;
//         }
//     }
//     return SUCCESS ;
// }

int Algebra::insert(char relName[ATTR_SIZE], int nAttrs, char record[][ATTR_SIZE]) {
    if(strcmp(relName,"RELATIONCAT") == 0 || strcmp(relName,"ATTRIBUTECAT") == 0) {
        return E_NOTPERMITTED ;
    }

    int relId = OpenRelTable::getRelId(relName);

    if(relId == E_RELNOTOPEN) {
        return E_RELNOTOPEN ;
    }

    RelCatEntry relCatEntry ;
    RelCacheTable::getRelCatEntry(relId,&relCatEntry);

    if(relCatEntry.numAttrs != nAttrs) {
        return E_NATTRMISMATCH ;
    }

    Attribute recordValues[nAttrs];

    for( int i = 0; i < nAttrs ; i++) {
        AttrCatEntry attrCatEntry ;
        AttrCacheTable::getAttrCatEntry(relId,i,&attrCatEntry);

        int type = attrCatEntry.attrType ;

        if(type == NUMBER) {
            if(isNumber(record[i])) {
                recordValues[i].nVal = atof(record[i]);
            } else {
                return E_ATTRTYPEMISMATCH;
            }
        } else if(type == STRING) {
            strncpy(recordValues[i].sVal,record[i],ATTR_SIZE);
            recordValues[i].sVal[ATTR_SIZE - 1] = '\0';
        }
    }
    return BlockAccess::insert(relId,recordValues);
}

int Algebra::select(char srcRel[ATTR_SIZE], char targetRel[ATTR_SIZE], char attr[ATTR_SIZE], int op, char strVal[ATTR_SIZE]) {
    int srcRelId = OpenRelTable::getRelId(srcRel);

    if(srcRelId < 0) {
        return E_RELNOTOPEN ;
    }

    AttrCatEntry attrCatEntry ;
    int retVal = AttrCacheTable::getAttrCatEntry(srcRelId,attr,&attrCatEntry);
    if(retVal != SUCCESS) {
        return E_ATTRNOTEXIST ;
    }

    Attribute attrVal;
    int type = attrCatEntry.attrType;
    if(type == NUMBER ) {
        if(isNumber(strVal)) {
            attrVal.nVal = atof(strVal);
        } else {
            return E_ATTRTYPEMISMATCH ;
        }
    } else if(type == STRING) {
        strcpy(attrVal.sVal,strVal);
    }

    RelCatEntry srcRelCat ;
    RelCacheTable::getRelCatEntry(srcRelId,&srcRelCat);
    int src_nAttrs = srcRelCat.numAttrs ;

    char attr_names[src_nAttrs][ATTR_SIZE] ;
    int  attr_types[src_nAttrs] ;

    for(int i = 0; i < src_nAttrs; i++) {
        AttrCacheTable::getAttrCatEntry(srcRelId,i,&attrCatEntry);
        strcpy(attr_names[i],attrCatEntry.attrName);
        attr_types[i] = attrCatEntry.attrType ;
    }

    int ret = Schema::createRel(targetRel,src_nAttrs,attr_names,attr_types);
    if(ret != SUCCESS) {
        return ret ;
    }

   int targetRelId =  OpenRelTable::openRel(targetRel);

    if(targetRelId < 0) {
        Schema::deleteRel(targetRel);
        return targetRelId ;
    }


    RelCacheTable::resetSearchIndex(srcRelId);
    //AttrCacheTable::resetSearchIndex(srcRelId,attr); needed only when B+ tree is implemented

    Attribute record[src_nAttrs] ;

    while(BlockAccess::search(srcRelId,record,attr,attrVal,op) == SUCCESS) {
        int ret = BlockAccess::insert(targetRelId,record);

        if(ret != SUCCESS) {
            Schema::closeRel(targetRel);
            Schema::deleteRel(targetRel);
            return ret ;
        }
    }

    Schema::closeRel(targetRel);

    return SUCCESS ;
}

int Algebra::project(char srcRel[ATTR_SIZE], char targetRel[ATTR_SIZE]) {
    int srcRelId = OpenRelTable::getRelId(srcRel);
    if(srcRelId == E_RELNOTOPEN) {
        return E_RELNOTOPEN ;
    }

    RelCatEntry srcRelCat ;
    RelCacheTable::getRelCatEntry(srcRelId,&srcRelCat);
    int numAttrs = srcRelCat.numAttrs ;

    char attrNames[numAttrs][ATTR_SIZE];
    int attrTypes[numAttrs];

    AttrCatEntry attr ;
    for(int i = 0; i < numAttrs; i++ ) {
        AttrCacheTable::getAttrCatEntry(srcRelId,i,&attr);
        strncpy(attrNames[i],attr.attrName,ATTR_SIZE);
        attrNames[i][ATTR_SIZE -1] = '\0' ;
        attrTypes[i] = attr.attrType ;
    }

    int retVal = Schema::createRel(targetRel,numAttrs,attrNames,attrTypes);
    if(retVal < 0) {
        return retVal ;
    }

    int targetRelId = OpenRelTable::openRel(targetRel) ;
    if(targetRelId < 0) {
        Schema::deleteRel(targetRel);
        return targetRelId ;
    }

    RelCacheTable::resetSearchIndex(srcRelId);
    Attribute record[numAttrs];

    while(BlockAccess::project(srcRelId,record) == SUCCESS) {
        int ret = BlockAccess::insert(targetRelId,record);

        if(ret != SUCCESS) {
            Schema::closeRel(targetRel);
            Schema::deleteRel(targetRel);
            return ret;
        }
    }

    Schema::closeRel(targetRel);
    return SUCCESS;
}


int Algebra::project(char srcRel[ATTR_SIZE], char targetRel[ATTR_SIZE], int tar_nAttrs, char tar_Attrs[][ATTR_SIZE]) {
    int srcRelId = OpenRelTable::getRelId(srcRel);

    if(srcRelId < 0) {
        return E_RELNOTOPEN ;
    }

    RelCatEntry srcRelCat ;
    RelCacheTable::getRelCatEntry(srcRelId,&srcRelCat);
    int numAttrs = srcRelCat.numAttrs ;

    int attr_offset[tar_nAttrs] ;
    int attr_types[tar_nAttrs] ;

    AttrCatEntry attr ;

    for(int i = 0; i < tar_nAttrs; i++) {
        int ret = AttrCacheTable::getAttrCatEntry(srcRelId,tar_Attrs[i],&attr);

        if(ret != SUCCESS) {
            return E_ATTRNOTEXIST ;
        }

        attr_offset[i] = attr.offset ;
        attr_types[i] = attr.attrType ;
    }

    int retVal = Schema::createRel(targetRel,tar_nAttrs,tar_Attrs,attr_types);
    if(retVal < 0) {
        return retVal ;
    }

    int targetRelId = OpenRelTable::openRel(targetRel) ;
    if(targetRelId < 0) {
        Schema::deleteRel(targetRel);
        return targetRelId ;
    }

    RelCacheTable::resetSearchIndex(srcRelId);

    Attribute record[numAttrs];

    while(BlockAccess::project(srcRelId, record) == SUCCESS) {
        Attribute proj_record[tar_nAttrs];

        for(int i = 0; i < tar_nAttrs; i++) {
            proj_record[i] = record[attr_offset[i]] ;
        }

        int ret = BlockAccess::insert(targetRelId, proj_record);

        if(ret != SUCCESS) {
            Schema::closeRel(targetRel);
            Schema::deleteRel(targetRel);
            return ret ;
        }
    }
    Schema::closeRel(targetRel) ;
    return SUCCESS ;
}