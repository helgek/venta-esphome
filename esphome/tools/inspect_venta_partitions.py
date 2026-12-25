#!/usr/bin/env python3
"""B18: offline ESP32 partition geometry and capacity screening.
Reads only a supplied partition table or one explicit sector of a local backup.
No device access, upload, repartitioning, flash, firmware execution or approval.
"""
import argparse
from dataclasses import dataclass
import hashlib
import json
from pathlib import Path
import re
import struct

SECTOR=0x1000
TABLE_BYTES=0xC00
DEFAULT_OFFSET=0x8000
FLASH_SIZES=(2*1024**2,4*1024**2,8*1024**2,16*1024**2,32*1024**2)
REFERENCE_FLASH=0x400000
REFERENCE_SECTOR_SHA="b85b932c83bfc3c217b89be9bf4496e324dba1e9b73ef90f17649568a03a41cd"
KNOWN_NAMES=frozenset(("nvs","otadata","app0","app1","eeprom","spiffs","factory","ota_0","ota_1","phy_init","nvs_keys","coredump"))
MD5_PREFIX=b"\xeb\xeb"+b"\xff"*14

class LayoutError(ValueError):
    """Fixed errors; never echo source file paths or arbitrary labels."""

@dataclass(frozen=True)
class Partition:
    kind:int
    subtype:int
    offset:int
    size:int
    name:str
    flags:int

REFERENCE=(
    Partition(1,2,0x9000,0x5000,"nvs",0),
    Partition(1,0,0xe000,0x2000,"otadata",0),
    Partition(0,0x10,0x10000,0x1e0000,"app0",0),
    Partition(0,0x11,0x1f0000,0x1e0000,"app1",0),
    Partition(1,0x82,0x3d0000,0x8000,"eeprom",0),
    Partition(1,0x82,0x3d8000,0x28000,"spiffs",0),
)

def validate_source_size(flash_bytes,table_offset):
    if flash_bytes not in FLASH_SIZES:raise LayoutError("Unsupported or unknown flash capacity.")
    if type(table_offset) is not int or table_offset<SECTOR or table_offset%SECTOR or table_offset+SECTOR>flash_bytes:
        raise LayoutError("Invalid explicit table offset.")

def parse_table(data,flash_bytes,table_offset=DEFAULT_OFFSET):
    validate_source_size(flash_bytes,table_offset)
    if len(data) not in (TABLE_BYTES,SECTOR):raise LayoutError("Expected 0xC00 table or 0x1000 flash sector.")
    if any(v!=255 for v in data[TABLE_BYTES:]):raise LayoutError("Unexpected non-erased sector tail.")
    partitions=[];names=set();integrity="legacy_no_md5";terminated=False
    for pos in range(0,TABLE_BYTES,32):
        row=data[pos:pos+32]
        if row==b"\xff"*32:
            if any(v!=255 for v in data[pos:]):raise LayoutError("Unexpected data following terminator.")
            terminated=True;break
        if row[:2]==b"\xeb\xeb":
            if row[:16]!=MD5_PREFIX or row[16:]!=hashlib.md5(data[:pos],usedforsecurity=False).digest():
                raise LayoutError("Partition table MD5 mismatch.")
            if any(v!=255 for v in data[pos+32:]):raise LayoutError("Unexpected data following MD5.")
            integrity="md5_valid";terminated=True;break
        if len(partitions)>=95:raise LayoutError("Too many entries.")
        magic,kind,subtype,offset,size,label,flags=struct.unpack("<HBBII16sI",row)
        if magic!=0x50aa:raise LayoutError("Unrecognized table entry.")
        raw=label.split(b"\0",1)[0]
        if not raw or any(label[len(raw):]) or not re.fullmatch(rb"[A-Za-z0-9_.-]{1,16}",raw):
            raise LayoutError("Unsupported partition label format.")
        name=raw.decode("ascii")
        if name in names:raise LayoutError("Duplicate partition label.")
        names.add(name)
        if offset<table_offset+SECTOR or offset%SECTOR or not size or size%SECTOR or offset+size>flash_bytes:
            raise LayoutError("Partition exceeds flash bounds or sector alignment.")
        if kind==0 and offset%0x10000:raise LayoutError("App start not 64 KiB aligned.")
        partitions.append(Partition(kind,subtype,offset,size,name,flags))
    if not terminated or not partitions:raise LayoutError("Empty or unterminated partition table.")
    ordered=sorted(partitions,key=lambda p:p.offset)
    if any(a.offset+a.size>b.offset for a,b in zip(ordered,ordered[1:])):
        raise LayoutError("Overlapping partitions.")
    ota_subtypes=[p.subtype for p in ordered if p.kind==0 and 0x10<=p.subtype<=0x1f]
    if len(ota_subtypes)!=len(set(ota_subtypes)):raise LayoutError("Duplicate OTA subtype.")
    return tuple(ordered),integrity

def assess(data,flash_bytes,table_offset=DEFAULT_OFFSET,*,candidate_bytes=None,write_payload_bytes=None):
    if candidate_bytes is not None and (type(candidate_bytes) is not int or candidate_bytes<1 or candidate_bytes>max(FLASH_SIZES)):
        raise LayoutError("Invalid candidate byte count.")
    if write_payload_bytes is not None and (type(write_payload_bytes) is not int or candidate_bytes is None or
            not candidate_bytes<=write_payload_bytes<=max(FLASH_SIZES)):
        raise LayoutError("Actual write payload requires candidate size and cannot be smaller.")
    parts,integrity=parse_table(data,flash_bytes,table_offset)
    reference=(parts==REFERENCE and flash_bytes==REFERENCE_FLASH and table_offset==DEFAULT_OFFSET)
    supported=reference and integrity=="md5_valid"
    normalized_sector_match=hashlib.sha256(data.ljust(SECTOR,b"\xff")).hexdigest()==REFERENCE_SECTOR_SHA
    apps=[p for p in parts if p.kind==0]
    slots=[p for p in apps if 0x10<=p.subtype<=0x1f]
    ota_data=[p for p in parts if p.kind==1 and p.subtype==0]
    dual=(len(apps)==2 and len(slots)==2 and {p.subtype for p in slots}=={0x10,0x11}
          and len(ota_data)==1 and ota_data[0].size==0x2000)
    # No claim about actual running/selected slot. Even a pair of well-formed
    # OTA slots can use custom bootloader/update semantics.
    capacity=[]
    for p in slots:
        capacity.append({
            "ota_index":p.subtype-0x10,"offset":p.offset,"capacity_bytes":p.size,
            "candidate_fits":None if candidate_bytes is None else candidate_bytes<=p.size,
            "candidate_remaining_bytes":None if candidate_bytes is None else p.size-candidate_bytes,
            "write_payload_fits":None if write_payload_bytes is None else write_payload_bytes<=p.size,
            "write_payload_remaining_bytes":None if write_payload_bytes is None else p.size-write_payload_bytes})
    target=next((x for x in capacity if x["ota_index"]==1),None) if dual else None
    blocked=[]
    if integrity!="md5_valid":blocked.append("table_integrity_not_md5_verified")
    if not reference:blocked.append("layout_not_reviewed_ah510_reference")
    elif not normalized_sector_match:blocked.append("table_bytes_differ_from_reviewed_reference")
    if not dual:blocked.append("not_exactly_two_standard_ota_slots")
    if candidate_bytes is None:blocked.append("candidate_size_missing")
    if write_payload_bytes is None:blocked.append("actual_updater_write_payload_unknown")
    if target and target["candidate_fits"] is False:blocked.append("candidate_exceeds_hypothetical_app1")
    if target and target["write_payload_fits"] is False:blocked.append("write_payload_exceeds_hypothetical_app1")
    if any(p.flags for p in parts):blocked.append("partition_flags_require_review")
    return {
        "schema":"venta-partition-layout-screen-v1",
        "flash_bytes":flash_bytes,"table_offset":table_offset,"integrity":integrity,
        "reference_geometry_matches":reference,"reviewed_geometry_and_md5_match":supported,
        "historical_reference_sector_sha256_matches_after_ff_padding":normalized_sector_match,
        "two_standard_ota_slots":dual,
        "partitions":[{"type":p.kind,"subtype":p.subtype,"offset":p.offset,"size":p.size,
                       "label":p.name if p.name in KNOWN_NAMES else None,"flags":p.flags} for p in parts],
        "candidate_bytes":candidate_bytes,"write_payload_bytes":write_payload_bytes,
        "ota_slot_capacity":capacity,
        "hypothetical_app1_target_if_original_running_app0":target,
        "layout_and_size_screen_pass":supported and not blocked,
        "blocking_reasons":blocked,
        "actual_running_and_target_slot_verified":False,
        "installation_authorized":False,
        "not_verified":["capture freshness or actual flash capacity","original app identity and bootloader compatibility",
                        "OTA updater target and actual write extent","eFuses, signing and encryption policy",
                        "data partition semantics, recovery and hardware safety"]
    }

def from_table(path,flash_bytes,table_offset=DEFAULT_OFFSET):
    validate_source_size(flash_bytes,table_offset)
    with path.open("rb") as f:data=f.read(SECTOR+1)
    if len(data)>SECTOR:raise LayoutError("Table file is too large; use explicit local backup mode instead.")
    return data,flash_bytes

def from_backup(path,table_offset=DEFAULT_OFFSET):
    # The full image is neither imported nor hashed; only read its declared
    # table sector. No NVS, application or other payload bytes are read.
    with path.open("rb") as f:
        f.seek(0,2);flash_bytes=f.tell()
        validate_source_size(flash_bytes,table_offset)
        f.seek(table_offset);data=f.read(SECTOR)
    if len(data)!=SECTOR:raise LayoutError("Backup is truncated.")
    return data,flash_bytes

def main(argv=None):
    p=argparse.ArgumentParser(description=__doc__)
    source=p.add_mutually_exclusive_group(required=True)
    source.add_argument("--table",type=Path,help="Local binary partition table/sector")
    source.add_argument("--backup",type=Path,help="Exact full local flash backup; reads table sector only")
    p.add_argument("--flash-mib",type=int,choices=(2,4,8,16,32),help="Independently known flash capacity for a standalone table")
    p.add_argument("--table-offset",type=lambda s:int(s,0),default=DEFAULT_OFFSET)
    p.add_argument("--candidate-bytes",type=int)
    p.add_argument("--write-payload-bytes",type=int)
    a=p.parse_args(argv)
    try:
        if a.table:
            if a.flash_mib is None:raise LayoutError("Standalone table requires independently known flash capacity.")
            data,size=from_table(a.table,a.flash_mib*1024**2,a.table_offset)
        else:
            if a.flash_mib is not None:raise LayoutError("Do not override backup-derived size.")
            data,size=from_backup(a.backup,a.table_offset)
        report=assess(data,size,a.table_offset,candidate_bytes=a.candidate_bytes,write_payload_bytes=a.write_payload_bytes)
        print(json.dumps(report,indent=2))
        return 0 if report["layout_and_size_screen_pass"] else 1
    except (LayoutError,OSError,struct.error):
        print(json.dumps({"layout_and_size_screen_pass":False,"installation_authorized":False,
                          "reason":"Invalid or unsupported partition data or input; review privately."},indent=2))
        return 2
if __name__=="__main__":raise SystemExit(main())
