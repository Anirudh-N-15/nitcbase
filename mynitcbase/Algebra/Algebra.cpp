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
    AttrCacheTable::resetSearchIndex(srcRelId,attr);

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

int Algebra::join(char srcRelation1[ATTR_SIZE], char srcRelation2[ATTR_SIZE], char targetRelation[ATTR_SIZE], char attribute1[ATTR_SIZE], char attribute2[ATTR_SIZE]) {
    // get the srcRelation1's rel-id using OpenRelTable::getRelId() method
    int relId1 = OpenRelTable::getRelId(srcRelation1);
    int relId2 = OpenRelTable::getRelId(srcRelation2);

    if(relId1 == E_RELNOTOPEN || relId2 == E_RELNOTOPEN) {
        return E_RELNOTOPEN ;
    }

    AttrCatEntry attrCatEntry1, attrCatEntry2;
    int ret1 = AttrCacheTable::getAttrCatEntry(relId1,attribute1,&attrCatEntry1);
    int ret2 = AttrCacheTable::getAttrCatEntry(relId2,attribute2,&attrCatEntry2);

    if(ret1 == E_ATTRNOTEXIST || ret2 == E_ATTRNOTEXIST) {
        return E_ATTRNOTEXIST ;
    }

    if(attrCatEntry1.attrType != attrCatEntry2.attrType) {
        return E_ATTRTYPEMISMATCH ;
    }

    RelCatEntry relCatEntry1, relCatEntry2;
    RelCacheTable::getRelCatEntry(relId1, &relCatEntry1);
    RelCacheTable::getRelCatEntry(relId2, &relCatEntry2);
    int nAttrs1 = relCatEntry1.numAttrs, nAttrs2 = relCatEntry2.numAttrs;

    for(int i=0; i<relCatEntry1.numAttrs; i++) {
        if(i == attrCatEntry1.offset) {
            continue;
        }

        AttrCatEntry temp1, temp2;
        AttrCacheTable::getAttrCatEntry(relId1, i, &temp1);
        int dupFoundRes = AttrCacheTable::getAttrCatEntry(relId2, temp1.attrName, &temp2);

        if(dupFoundRes == SUCCESS) return E_DUPLICATEATTR;
    }

    //create index for join attribute in relation 2
    int indexRes = BPlusTree::bPlusCreate(relId2, attribute2);
    if(indexRes != SUCCESS) return indexRes;

    // prepare the entries needed to create new table
    int nAttrsTarget = nAttrs1 + nAttrs2 - 1;
    char targetRelAttrNames[nAttrsTarget][ATTR_SIZE];
    int targetRelAttrTypes[nAttrsTarget];


    int fillIndex = -1;
    // copy table 1 entries to new table entries
    for(int i = 0; i < nAttrs1; i++) {
        AttrCatEntry temp;
        AttrCacheTable::getAttrCatEntry(relId1, i, &temp);

        fillIndex += 1;
        strcpy(targetRelAttrNames[fillIndex], temp.attrName);
        targetRelAttrTypes[fillIndex] = temp.attrType;
    }

    // copy table 2 entries to new table entries
    for(int i=0; i<nAttrs2; i++) {
        // skip the join attribute in the second table
        if(i == attrCatEntry2.offset) continue;

        AttrCatEntry temp;
        AttrCacheTable::getAttrCatEntry(relId2, i, &temp);

        fillIndex += 1;
        strcpy(targetRelAttrNames[fillIndex], temp.attrName);
        targetRelAttrTypes[fillIndex] = temp.attrType;
    }

    int createRes = Schema::createRel(targetRelation, nAttrsTarget, targetRelAttrNames, targetRelAttrTypes);
    if(createRes != SUCCESS) return createRes;

    int targetRelId = OpenRelTable::openRel(targetRelation);
    if(targetRelId < 0) {
        Schema::deleteRel(targetRelation);
        return targetRelId;
    }

    Attribute record1[nAttrs1];
    Attribute record2[nAttrs2];
    Attribute targetRecord[nAttrsTarget];

    // iterate through all records of rel1 to find matching records in rel2
    RelCacheTable::resetSearchIndex(relId1);
    while(BlockAccess::project(relId1, record1) == SUCCESS) {

        RelCacheTable::resetSearchIndex(relId2);
        AttrCacheTable::resetSearchIndex(relId2, attribute2);

        // iterate through all matching records in rel2
        while(BlockAccess::search(relId2, record2, attribute2, record1[attrCatEntry1.offset], EQ) == SUCCESS) {

            // create the record to insert
            int recordFillIndex = -1;
            for(int i=0; i<nAttrs1; i++) {
                recordFillIndex += 1;
                targetRecord[recordFillIndex] = record1[i];
            }
            for(int i=0; i<nAttrs2; i++) {
                if(i == attrCatEntry2.offset)
                continue;
                else {
                recordFillIndex += 1;
                targetRecord[recordFillIndex] = record2[i];
                }
            }

            // insert
            int insertRes = BlockAccess::insert(targetRelId, targetRecord);
            if(insertRes != SUCCESS) {
                OpenRelTable::closeRel(targetRelId);
                Schema::deleteRel(targetRelation);
                return E_DISKFULL;
            }
        }
    }
    OpenRelTable::closeRel(targetRelId);
    return SUCCESS;
}