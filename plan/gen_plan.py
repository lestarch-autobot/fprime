#!/usr/bin/env python3
"""Generates plan.json for QUAL-FCS. Edit here, never plan.json."""
import json
T="storeTester"; S="fileComponentStore"
def SD(c,r,st,seed,n=1): return f"event {T}.StoreDone(client={c}, record={r}, status={st}, seed=0x{seed:X}) count == {n}"
def LD(c,r,st,size,seed,n=1): return f"event {T}.LoadDone(client={c}, record={r}, status={st}, size={size}, seed=0x{seed:X}, mismatches=0) count == {n}"
def LE(c,r,size): return f"event {T}.LoadEitherDone(client={c}, record={r}, status=OK, size={size}, mismatches=0) count == 1"
def EV(name,n=1,**a): return f"event {S}.{name}({', '.join(f'{k}={v}' for k,v in a.items())}) count == {n}"
def D(ch,n): return f"delta({S}.{ch}) == {n}"
W=f"wait({T}.StoreDone, 5 s)"
B="bracket (2 samples)"
tests=[]; CHK={}
def t(id,title,purpose,setup,proc,wins,checks,knobs=(),evidence=""):
    assert len(purpose.split())<=15,(id,len(purpose.split()))
    CHK[id]=checks
    tests.append(dict(id=id,title=title,purpose=purpose,covers=[],covers_note="",setup=setup,procedure=proc,
      windows=[dict(name=n,start_id=a,end_id=b,reset=rs) for n,a,b,rs in wins],metrics=[],
      rationale=[dict(pred=p,text=src) for p,src,_ in checks],knobs=list(knobs),evidence=evidence))
PUR={"L2-4":"Shows a second store supersedes the first and a load returns the held bytes.","L2-5":"Shows the same as L2-4 for a second client and the largest record.","L3-2":"Shows a stored record and a record being re-stored load complete after a process kill.","L3-3":"Shows the same as L3-2 for a 4096-byte record."}
E="Record directory empty at run start (entry gate)."
t("L0-1","Image identity","Shows the running image reports the versions named in the manifest.",
  "Ref started by the bench, GDS attached.",["MARK(10)",B,"version.VERSION(ALL)",B,"MARK(11)"],[("W",10,11,False)],[],evidence="Svc.Version events compared with the manifest at deliver")
t("L0-2","Marker round trip","Shows markers round-trip and the store telemetry packet is sampled.",
  "L0-1 passed.",["MARK(12)",B,B,"MARK(13)"],[("W",12,13,False)],[],evidence="Marker pair; store packet samples")
t("L2-1","Store then load one record","Shows a stored record completes OK once and loads back with identical bytes.",
  E,["MARK(20)",B,"STORE(0, 1, 0x1111, 64, 0x1001)",W,"LOAD(0, 1, 0x1111, 64, 0x1001)",B,"MARK(21)"],[("W",20,21,False)],
  [(SD(0,1,"OK",0x1001),"SVC-FCS-001/003: one completion OK",[1,3]),
   (LD(0,1,"OK",64,0x1001),"SVC-FCS-002: the stored bytes return; pattern of decision 3",[2]),
   (D("StoresCompleted",1),"SVC-FCS-037; counter is boot-cumulative, only the change is judged",[37]),
   (D("LoadsCompleted",1),"SVC-FCS-037",[37])],
  knobs=["load_wrong_seed"],evidence="StoreDone OK, LoadDone OK mismatches 0, both counters +1")
t("L2-2","Largest record and one byte over","Shows the largest record stores and loads, and one byte more completes TOO_LARGE.",
  E,["MARK(22)",B,"STORE(0, 2, 0x2222, 4096, 0x2002)",W,"LOAD(0, 2, 0x2222, 4096, 0x2002)","STORE(0, 3, 0x2222, 4097, 0x2003)","LOAD(0, 3, 0x2222, 4097, 0x2003)",B,"MARK(23)"],[("W",22,23,False)],
  [(SD(0,2,"OK",0x2002),"SVC-FCS-001; 4096 = FileComponentStoreMaxRecordSize (SDD 3.4)",[1]),
   (LD(0,2,"OK",4096,0x2002),"SVC-FCS-002",[2]),
   (SD(0,3,"TOO_LARGE",0x2003),"SVC-FCS-030: 4097 > 4096",[30]),
   (EV("RequestRejected",client=0,record=3,status="TOO_LARGE"),"SVC-FCS-041 (SDD 5.4)",[41]),
   (LD(0,3,"NOT_FOUND",0,0x2003),"the rejected store wrote nothing",[])],
  knobs=["erase_before_load"],evidence="4096-byte round trip; TOO_LARGE with RequestRejected; record 0.3 absent")
t("L2-3","Two clients, same record number","Shows two clients using one record number each load their own data.",
  E,["MARK(24)",B,"STORE(0, 4, 0x3333, 128, 0x3001)",W,"STORE(1, 4, 0x3333, 128, 0x3002)",W,"LOAD(0, 4, 0x3333, 128, 0x3001)","LOAD(1, 4, 0x3333, 128, 0x3002)",B,"MARK(25)"],[("W",24,25,False)],
  [(SD(0,4,"OK",0x3001),"SVC-FCS-003",[3]),(SD(1,4,"OK",0x3002),"SVC-FCS-003",[3]),
   (LD(0,4,"OK",128,0x3001),"SVC-FCS-007: client 0 reads its own bytes",[7]),
   (LD(1,4,"OK",128,0x3002),"SVC-FCS-007: client 1 reads its own bytes",[7]),
   (D("StoresCompleted",2),"SVC-FCS-037",[37]),(D("LoadsCompleted",2),"SVC-FCS-037",[37])],
  knobs=["load_short"],evidence="Two StoreDone OK, two LoadDone OK with different seeds, counters +2")
for id,c,size,a,b,m in [("L2-4",0,64,0x4001,0x4002,26),("L2-5",1,4096,0x4101,0x4102,28)]:
    t(id,f"Held store: supersede and load the held value (client {c}, {size} bytes)",PUR[id],
      E,[f"MARK({m})",B,f"STORE_STORE_LOAD({c}, 5, 0x4444, {size}, 0x{a:X}, 0x{b:X})",W+" (the SUPERSEDED completion)",W+" (the OK completion at the schedule call)",B,f"MARK({m+1})"],[("W",m,m+1,False)],
      [(SD(c,5,"SUPERSEDED",a),"SVC-FCS-026; the three requests are sent in one tester handler, so a schedule call falls between them less than once in 1000 runs (1 Hz schedule, handler under 1 ms)",[26]),
       (LD(c,5,"OK",size,b),"SVC-FCS-044 and 005: the held (latest) bytes return",[44,5]),
       (f"event {T}.LoadDone(client={c}, record=5, status=OK, size={size}, seed=0x{b:X}, mismatches=0) precedes event {T}.StoreDone(client={c}, record=5, status=OK, seed=0x{b:X})","SVC-FCS-044: the load completed before the store was written",[44]),
       (SD(c,5,"OK",b),"SVC-FCS-025: the held store is written at the schedule call",[])],
      evidence="StoreDone SUPERSEDED (first seed), LoadDone OK (second seed) before StoreDone OK (second seed)")
t("L3-1","Record survives a restart","Shows the latest value stored OK loads with identical bytes after a restart.",
  E,["MARK(30)",B,"STORE(0, 1, 0x1111, 64, 0x5001)",W,"STORE(0, 1, 0x1111, 64, 0x5002)",W,"MARK(31)","action: restart","MARK(32)",B,"LOAD(0, 1, 0x1111, 64, 0x5002)",B,"MARK(33)"],
  [("W1",30,31,False),("R",31,32,True),("W2",32,33,False)],
  [(SD(0,1,"OK",0x5001),"first value stored",[]),(SD(0,1,"OK",0x5002),"second value stored",[]),
   (LD(0,1,"OK",64,0x5002),"SVC-FCS-008 and 005: the later value returns after the restart",[8,5])],
  knobs=["load_wrong_seed"],evidence="Two StoreDone OK in W1; one boot in R; LoadDone OK with the second seed in W2")
for id,size,rr,sr,a,b,s,m in [("L3-2",64,6,6,0x6001,0x6002,0x6003,34),("L3-3",4096,7,3,0x7001,0x7002,0x7003,38)]:
    t(id,f"Process kill while re-storing ({size} bytes)",PUR[id],
      E,[f"MARK({m})",B,f"STORE(1, {sr}, 0x6666, {size}, 0x{s:X})",W,f"STORE(0, {rr}, 0x6666, {size}, 0x{a:X})",W,f"STORE_ALTERNATE(0, {rr}, 0x6666, {size}, 0x{a:X}, 0x{b:X}, 1000000)",f"MARK({m+1})","action: kill_restart (SIGKILL at a bench-random time within 3 s; prints EVIDENCE kill_t)",f"MARK({m+2})",B,f"LOAD(1, {sr}, 0x6666, {size}, 0x{s:X})",f"LOAD_EITHER(0, {rr}, 0x6666, {size}, 0x{a:X}, 0x{b:X})",B,f"MARK({m+3})"],
      [("W1",m,m+1,False),("R",m+1,m+2,True),("W2",m+2,m+3,False)],
      [(SD(1,sr,"OK",s),"sentinel stored before the kill",[]),
       (LD(1,sr,"OK",size,s),"SVC-FCS-008: a record stored OK survives the kill",[8]),
       (LE(0,rr,size),"the record being re-stored is complete and equals one of its two values (size checked: a truncated record fails); either seed is accepted because the kill time is not controlled",[])],
      evidence="Sentinel LoadDone OK; LoadEitherDone OK full size, mismatches 0; kill time in bench evidence")
t("L5-1","One copy damaged on disk","Shows a load with copy A damaged completes OK from copy B.",
  E,["MARK(50)",B,"STORE(1, 1, 0x5555, 64, 0x8001)",W,"action: corrupt c1_r1.a (flip one data byte)","LOAD(1, 1, 0x5555, 64, 0x8001)","STORE(1, 1, 0x5555, 64, 0x8002)",W,"LOAD(1, 1, 0x5555, 64, 0x8002)",B,"MARK(51)"],[("W",50,51,False)],
  [(EV("RecordCopyInvalid",client=1,record=1,copy="A",defect="CRC"),"SVC-FCS-009/016: the CRC rejects copy A; exactly one, so the second store repaired it (SVC-FCS-011)",[9]),
   (LD(1,1,"OK",64,0x8001),"SVC-FCS-009/015: a second copy exists and is used",[9]),
   (LD(1,1,"OK",64,0x8002),"the next store and load work",[])],
  knobs=["erase_before_load"],evidence="RecordCopyInvalid(1.1, A, CRC) once; both loads OK")
t("L5-2","Both copies damaged on disk","Shows a load with both copies damaged completes CORRUPT with size zero.",
  E,["MARK(52)",B,"STORE(1, 2, 0x5555, 64, 0x8003)",W,"action: corrupt c1_r2.a (flip one data byte)","action: corrupt c1_r2.b (flip one data byte)","LOAD(1, 2, 0x5555, 64, 0x8003)",B,"MARK(53)"],[("W",52,53,False)],
  [(EV("RecordCorrupt",client=1,record=2,defectA="CRC",defectB="CRC"),"SVC-FCS-009/017: each of the two copies carries its own CRC",[9]),
   (LD(1,2,"CORRUPT",0,0x8003),"SVC-FCS-017/022: size zero",[22]),
   (D("RequestsFailed",1),"SVC-FCS-038",[38])],
  evidence="RecordCorrupt(1.2, CRC, CRC); LoadDone CORRUPT size 0; RequestsFailed +1")
t("L5-3","Record never stored","Shows a load of a record never stored completes NOT_FOUND with size zero.",
  "Record 1.7 is never stored by any test.",["MARK(54)",B,"LOAD(1, 7, 0x5555, 64, 0x8004)",B,"MARK(55)"],[("W",54,55,False)],
  [(EV("RecordNotFound",client=1,record=7),"SVC-FCS-018",[18]),(LD(1,7,"NOT_FOUND",0,0x8004),"SVC-FCS-018/022",[22]),(D("RequestsFailed",1),"SVC-FCS-038",[38])],
  evidence="RecordNotFound(1.7); LoadDone NOT_FOUND size 0; RequestsFailed +1")
t("L5-4","Wrong type tag and short buffer","Shows a wrong type tag completes TAG_MISMATCH and a short buffer BUFFER_TOO_SMALL.",
  E,["MARK(56)",B,"STORE(1, 0, 0x5555, 64, 0x8005)",W,"LOAD(1, 0, 0x5556, 64, 0x8005)","LOAD(1, 0, 0x5555, 63, 0x8005)",B,"MARK(57)"],[("W",56,57,False)],
  [(LD(1,0,"TAG_MISMATCH",0,0x8005),"SVC-FCS-019/022",[22]),(LD(1,0,"BUFFER_TOO_SMALL",0,0x8005),"SVC-FCS-020/022",[22]),
   (EV("RequestRejected",client=1,record=0,status="TAG_MISMATCH"),"SVC-FCS-041",[41]),(EV("RequestRejected",client=1,record=0,status="BUFFER_TOO_SMALL"),"SVC-FCS-041",[41])],
  evidence="Two failed loads with size 0; two RequestRejected")
t("L6-1","Rejected requests change nothing","Shows out-of-range requests and erase commands are rejected and change no record.",
  E,["MARK(60)",B,"STORE(0, 0, 0x1111, 64, 0x9000)",W,"STORE(0, 8, 0x1111, 64, 0x9001)","LOAD(0, 8, 0x1111, 64, 0x9001)","ERASE_RECORD(8, 0)","ERASE_RECORD(0, 8)","ERASE_ALL(0)","LOAD(0, 0, 0x1111, 64, 0x9000)",B,"MARK(61)"],[("W",60,61,False)],
  [(SD(0,8,"INVALID_RECORD",0x9001),"SVC-FCS-028: record 8 = FileComponentStoreRecordsPerClient (SDD 3.4)",[28]),
   (LD(0,8,"INVALID_RECORD",0,0x9001),"SVC-FCS-028/022",[]),
   (EV("RequestRejected",2,client=0,record=8,status="INVALID_RECORD"),"SVC-FCS-041; the run emits at most 7 RequestRejected per boot, below the limit of 10 (SDD 5.4)",[41]),
   (EV("EraseInvalid",client=8,record=0),"SVC-FCS-034: client 8 = ComponentStoreClientPorts",[34]),
   (EV("EraseInvalid",client=0,record=8),"SVC-FCS-034",[34]),
   (EV("EraseAllKeyInvalid",key="0x0"),"SVC-FCS-042: key differs from 0x45524153 (SDD 3.6.5)",[42]),
   (LD(0,0,"OK",64,0x9000),"the sentinel record is unchanged",[]),
   (D("StoresCompleted",1),"only the sentinel store completed OK",[])],
  evidence="INVALID_RECORD twice, three refused erases, sentinel still loads")
t("L6-2","Erase one record","Shows the erase-record command removes that record only.",
  "L2-3 ran (records 0.4 and 1.4 hold 128 bytes, tag 0x3333, seeds 0x3001 and 0x3002).",
  ["MARK(62)",B,"LOAD(0, 4, 0x3333, 128, 0x3001)","ERASE_RECORD(0, 4)","LOAD(0, 4, 0x3333, 128, 0x3001)","LOAD(1, 4, 0x3333, 128, 0x3002)",B,"MARK(63)"],[("W",62,63,False)],
  [(LD(0,4,"OK",128,0x3001),"the record exists before the erase",[]),
   (EV("RecordErased",client=0,record=4),"SVC-FCS-032",[]),
   (LD(0,4,"NOT_FOUND",0,0x3001),"SVC-FCS-032",[32]),
   (EV("RecordNotFound",client=0,record=4),"SVC-FCS-018",[18]),
   (LD(1,4,"OK",128,0x3002),"the other client's record is untouched",[])],
  knobs=["load_short"],evidence="Load OK, RecordErased(0.4), load NOT_FOUND, record 1.4 still loads")
t("L7-1","Erase, then a known final image read outside the store","Shows both erase commands remove records and new files hold two CRC-protected copies.",
  "L2-3 ran (record 1.4) and L5-1 ran (record 1.1); all earlier tests ran.",
  ["MARK(70)",B,"LOAD(1, 4, 0x3333, 128, 0x3002)","ERASE_RECORD(1, 4)","LOAD(1, 4, 0x3333, 128, 0x3002)","ERASE_ALL(0x45524153)","LOAD(1, 1, 0x5555, 64, 0x8002)","STORE(0, 0, 0x7777, 256, 0xF1F1)",W,"STORE(1, 0, 0x7777, 256, 0xF2F2)",W,"action: read_store_files (EVIDENCE: name, size and hex of every file in the record directory)",B,"MARK(71)"],[("W",70,71,False)],
  [(LD(1,4,"OK",128,0x3002),"the record exists before the erase",[]),
   (LD(1,4,"NOT_FOUND",0,0x3002),"SVC-FCS-032",[32]),
   (EV("AllErased",failures=0),"SVC-FCS-033",[33]),
   (LD(1,1,"NOT_FOUND",0,0x8002),"SVC-FCS-033",[33]),
   (SD(0,0,"OK",0xF1F1),"final image record",[]),(SD(1,0,"OK",0xF2F2),"final image record",[]),
   ({"helper":"final_image","text":"the record directory holds exactly c0_r0.a, c0_r0.b, c1_r0.a, c1_r0.b, each a valid record file of the known data","args":{}},
    "SVC-FCS-009 and SDD 4: file names, magic, version, header fields, generation 1, CRC-32 (IEEE 802.3, start 0xFFFFFFFF, complemented, big-endian) recomputed by the auditor; data regenerated by decision 3",[9])],
  evidence="Two NOT_FOUND after the erases; bench evidence: exactly four files, each parsed and checked outside the UUT")
# ---- requirements
sysreq={}
for te in tests:
    for p,_,rs in CHK[te["id"]]:
        for r in rs: sysreq.setdefault(r,{}).setdefault(te["id"],[]).append(p["text"] if isinstance(p,dict) else p)
why={4:"threading order is not observable from the ground",6:"file reads are not observable from the ground",
 10:"which files a first store writes is observable only with Os stubs",11:"needs a fault injected between stores",12:"a sequence of Os calls",
 13:"a kill inside a write cannot be placed or shown on this bench (one write per schedule call, SIGKILL keeps the page cache); unit test InterruptedStore forces every interruption point",
 14:"needs copies of chosen generations",15:"L5-1 shows it once",16:"L5-1 shows it once",17:"L5-2 shows it once",19:"L5-4 shows it once",20:"L5-4 shows it once",
 21:"needs a record both corrupt and mismatched",23:"no storage fault can be planted on the Linux bench without changing the image",24:"Ref is configured ON_SCHEDULE; one image, one mode",
 25:"a schedule call is not observable from the ground; every system store depends on it",27:"needs an unconnected schedule input",29:"the tester cannot send a null buffer",
 31:"queue overflow is not reachable at GDS command rates",35:"no storage fault can be planted",36:"needs an erase between a store and the next schedule call",39:"inspection of the FPP model",
 40:"no storage fault can be planted",43:"queue overflow is not reachable at GDS command rates",45:"needs more than 10 failures of one kind in 60 s; unit test with time control"}
req={}
for n in range(1,46):
    k=f"SVC-FCS-{n:03d}"; ts=sysreq.get(n,{})
    if len(ts)>=2:
        req[k]=dict(tests=sorted(ts),verification=", ".join(sorted(ts))+" + UT",note="; ".join(f"{i}: {' AND '.join(ps + ([f'event {T}.UnexpectedCompletion count == 0'] if n==3 else []))}" for i,ps in sorted(ts.items())))
        for te in tests:
            if te["id"] in ts: te["covers"].append(k)
    else:
        one=f"one system test ({', '.join(ts)}), not counted: second test not designed. " if ts else ""
        req[k]=dict(tests=[],verification=("Inspection" if n==39 else "UT only"),note=one+why.get(n,"unit test is the verification"))
pat=r"client (?P<client>\d+) record (?P<record>\d+)"
plan=dict(
 name="QUAL-FCS — Svc.FileComponentStore on Ref (Linux)",
 markers=dict(command="cmdDisp.CMD_NO_OP_STRING",event="cmdDisp.NoOpStringReceived",arg="id",reserved_min=4294901760),
 event_patterns={"cmdDisp.NoOpStringReceived":r"Received a NO-OP string=(?P<id>\d+)$",
  f"{T}.StoreDone":rf"Store done {pat}: (?P<status>\w+) seed (?P<seed>0x[0-9a-fA-F]+)$",
  f"{T}.LoadDone":rf"Load done {pat}: (?P<status>\w+) size (?P<size>\d+) seed (?P<seed>0x[0-9a-fA-F]+) mismatches (?P<mismatches>\d+)$",
  f"{T}.LoadEitherDone":rf"Load either done {pat}: (?P<status>\w+) size (?P<size>\d+) seed (?P<seed>0x[0-9a-fA-F]+) mismatches (?P<mismatches>\d+)$",
  f"{T}.UnexpectedCompletion":rf"Unexpected completion {pat}: (?P<status>\w+)$",
  f"{S}.RecordNotFound":r"Record (?P<client>\d+)\.(?P<record>\d+) not found$",
  f"{S}.RecordCopyInvalid":r"Record (?P<client>\d+)\.(?P<record>\d+) copy (?P<copy>\w+) rejected: (?P<defect>\w+)$",
  f"{S}.RecordCorrupt":r"Record (?P<client>\d+)\.(?P<record>\d+) has no valid copy: A (?P<defectA>\w+), B (?P<defectB>\w+)$",
  f"{S}.RequestRejected":r"Request for record (?P<client>\d+)\.(?P<record>\d+) completed with (?P<status>\w+)$",
  f"{S}.RecordErased":r"Record (?P<client>\d+)\.(?P<record>\d+) erased$",
  f"{S}.EraseInvalid":r"Cannot erase record (?P<client>\d+)\.(?P<record>\d+): outside the configured range$",
  f"{S}.EraseAllKeyInvalid":r"Erase all refused: key (?P<key>0x[0-9a-fA-F]+) is wrong$",
  f"{S}.AllErased":r"Erase all finished, (?P<failures>\d+) failures$",
  f"{S}.StorageError":r"Record (?P<client>\d+)\.(?P<record>\d+) storage operation (?P<op>\w+) failed with status (?P<status>-?\d+)$"},
 packets={"store":[f"{S}.StoresCompleted",f"{S}.LoadsCompleted",f"{S}.RequestsFailed",f"{S}.StoresPending"]},
 std_complete=["both markers present","commands_sent == count(event cmdDisp.OpCodeDispatched)","event cmdDisp.TooManyCommands count == 0","store samples >= 2"],
 abs={"ABS":[f"event {S}.StorageError count == 0",f"event {T}.UnexpectedCompletion count == 0"]},
 helpers_module="planted_faults.py",
 helpers=[dict(instance=T,component="ComponentStoreTester",src="TestDeploymentsProject/Ref/ComponentStoreTester",repo="https://github.com/lestarch-autobot/fprime")],
 uut="Svc.FileComponentStore (fprime)",
 deployment="TestDeploymentsProject/Ref with fileComponentStore (ON_SCHEDULE, 1 Hz rate group) and the harness-only component storeTester on client ports 0 and 1; both are committed into Ref's topology",
 coverage=dict(ut=dict(lines_min=95),system=dict(lines_min=75),
   not_covered_ack=["storage-failure branches (STORAGE_ERROR, erase EXECUTION_ERROR, MKDIR): not plantable on the bench, unit tests cover them","queue-overflow hooks: not reachable at GDS command rates, unit tests cover them","ON_REQUEST mode: Ref is configured ON_SCHEDULE, unit tests cover it"],
   rationale="Baselines of the skill. UT can force every Os failure through stubs; the Linux bench cannot plant storage or queue faults without changing the image."),
 reboot_min_backstep_s=1,
 image_version=dict(policy="required"),
 requirements=req, waivers=[],
 scope=["- UUT: `Svc.FileComponentStore` and the `Svc.ComponentStore` interface, SHA in the manifest.",
  "- Decision needed at gate 1: system tests run in Ref on a Linux host with `fileComponentStore` (record directory `./store`, `ON_SCHEDULE`, `schedIn` on the 1 Hz rate group) and the harness-only `storeTester` (two `Svc.ComponentStoreClient` port sets, client indices 0 and 1) added to Ref's topology; no hardware; power loss = SIGKILL (the page cache survives, media behaviour is not tested). Forcing constraint: the component has no mission deployment. `ON_REQUEST` mode has no system test. [I] designer's assumption; the human was asked (question 12) and has not answered.",
  "- Ground system: fprime-gds from the manifest.",
  "- Out of scope: other store implementations, a dump command in the UUT, clients other than the tester."],
 entry_gates=["- L0: desk-checked; bench confirmation pending.",
  "- Stage-1 close: `fprime-util check` on `Svc/FileComponentStore` passes with every row of the SDD unit-test list implemented.",
  "- Image: Ref built from the manifest SHAs; dictionary from that build.",
  "- Marker round trip: `cmdDisp.CMD_NO_OP_STRING(\"<id>\")` echoed as `NoOpStringReceived` with the same decimal id (L0-2).",
  "- Record directory empty at run start (bench recipe removes `./store`).",
  "- Bench actions `restart` (SIGTERM, wait for exit, start), `kill_restart` (SIGKILL at a bench-random time, start; prints `EVIDENCE {\"kill_t\": …}`), `corrupt <file>` (flip one data byte of the named record file) and `read_store_files` are defined in `bench.json`.",
  "- `boot_event` = `storeTester.Started`, emitted once by the tester when its task starts and by no command."],
 final_state=dict(accepted_evidence="L7-1 bench read of the record directory",rationale="The files are read by the bench, outside the UUT; the auditor parses the header and recomputes the CRC-32 and the data pattern from the seeds in the plan."),
 levels=["L0 provenance/feasibility · L2 functional · L3 persistence/restart · L5 fault paths · L6 negative controls · L7 final state. No L4: the request states no performance goal."],
 not_covered=["- Storage operation failures (SVC-FCS-023, 035, 040) and the event limit (045): no plantable mechanism on a Linux file system without changing the image; unit tests with Os stubs.",
  "- Queue overflow (031, 043): not reachable at GDS command rates; unit tests.",
  "- `ON_REQUEST` mode (024) and mode-versus-connection (027): one image, one configuration; unit tests.",
  "- A kill inside a write (013): cannot be placed or shown on this bench; L3-2 and L3-3 show only that records are complete after a kill at an uncontrolled time. Unit test InterruptedStore forces every interruption point.",
  "- `StoresPending` above zero (038): a held store lasts at most 1 s and is not reliably sampled; unit test Telemetry.",
  "- Real power loss and media behaviour (file-system journal, flash wear): SIGKILL keeps the kernel page cache; not provable on this bench."],
 decision_log=["1. 2026-12-31 designer — test deployment = Ref on Linux, no hardware, SIGKILL for power loss; human asked (question 12), no answer; DECISION NEEDED at gate 1 (scope line 2).",
  "2. 2026-12-31 designer — marker = `cmdDisp.CMD_NO_OP_STRING` with the decimal id as the string.",
  "3. 2026-12-31 designer — data pattern: byte i (from 0) of a record with seed s is the low 8 bits of x, where x = (s XOR ((i + 1) * 0x9E3779B9)) mod 2^32, x = 0xFFFFFFFF if that is 0, then x ^= x << 13; x ^= x >> 17; x ^= x << 5, each mod 2^32. The tester generates and checks it; the auditor regenerates it for L7-1. Before each load the tester fills the whole destination buffer with the complement of the expected pattern; store and load buffers are separate memory; `mismatches` is counted over the returned `size` bytes and `size` is the returned buffer's size.",
  "4. 2026-12-31 designer — a requirement is counted as system-verified only with two tests that share no planted fault; the others are verified by unit test, reason in the traceability note.",
  "5. 2026-12-31 designer — tester commands (all arguments integers). `STORE(client, record, tag, size, seed)`: fills a store buffer of `size` bytes with the pattern and sends it on `storeOut[client]`; emits `StoreDone(client, record, status, seed)` at the completion. `LOAD(client, record, tag, capacity, seed)`: sends a poisoned buffer of `capacity` bytes on `loadOut[client]`; emits `LoadDone(client, record, status, size, seed, mismatches)` with the returned size and the count of bytes that differ from the pattern of `seed`. `STORE_STORE_LOAD(client, record, tag, size, a, b)`: in one handler sends a store with seed a, a store with seed b and a load expecting b; emits two `StoreDone` and one `LoadDone`. `STORE_ALTERNATE(client, record, tag, size, a, b, n)`: n stores alternating seeds a and b from two buffers, each sent as soon as its buffer is returned; no per-store event; one `StoreAlternateDone` at the end (not reached when the process is killed). `LOAD_EITHER(client, record, tag, capacity, a, b)`: as `LOAD`, compared against both patterns; emits `LoadEitherDone` with the seed of the better match and its mismatches.",
  "6. 2026-12-31 designer — tester events. `Started`: once, when the tester task starts. `UnexpectedCompletion(client, record, status)`: a completion whose buffer address or capacity differs from the request's, a completion with no request outstanding on that port and record, or a second completion for one request. The tester commands respond OK when the request is sent; the completion is reported by event only.",
  "7. 2026-12-31 designer — records used: 0.0 L6-1 then L7-1; 0.1 L2-1, L3-1; 0.2, 0.3 L2-2; 0.4, 1.4 L2-3, L6-2, L7-1; 0.5 L2-4; 1.5 L2-5; 0.6, 1.6 L3-2; 0.7, 1.3 L3-3; 1.1 L5-1; 1.2 L5-2; 1.7 never stored (L5-3); 1.0 L5-4 then L7-1."],
 tests=tests)
json.dump(plan,open("plan.json","w"),indent=1,ensure_ascii=False); open("plan.json","a").write("\n")
print(len(tests),"tests; counted:",[k[-3:] for k,r in req.items() if r["tests"]])
