import json,re
plan=json.load(open('/home/ubuntu/repos/campaign/plan/plan.json'))
p='/home/ubuntu/repos/fprime/Svc/FileComponentStore/docs/sdd.md'; s=open(p).read().rstrip('\n')
i=s.find('\n## Tests'); s=s[:i].rstrip('\n') if i>0 else s
def cell(m):
    k=m.group(1); r=plan['requirements'][k]
    base="Inspection" if k=="SVC-FCS-039" else "Unit Test"
    v=base+("; System Test "+", ".join(r['tests']) if r['tests'] else "")
    return f"| {k} | {m.group(2)} | {v} |"
s=re.sub(r"^\| (SVC-FCS-\d+) \| (.*) \| [^|]+ \|$",cell,s,flags=re.M)
ut=[
("StoreLoad","A store completes once with its buffer; a load returns the same bytes.",[1,2,3,5,37]),
("AsyncReturn","A request returns before any Os call is made for it.",[4]),
("LoadReadsStorage","Each load with no held store opens and reads the record files.",[6]),
("Restart","A second component instance on the same directory loads the stored bytes.",[8]),
("ClientIsolation","Clients using one record number never see each other's data.",[7]),
("TwoCopies","The first store writes copies A and B, each with a valid CRC-32.",[9,10]),
("ReplaceOrder","Later stores replace an invalid copy first, otherwise the older copy.",[11]),
("GenerationWrap","The newer copy is chosen correctly across generation wraparound.",[11,14]),
("AtomicReplace","A copy is written to a temporary file, flushed, then renamed.",[12]),
("InterruptedStore","Stopping or failing a store at any Os call leaves the previous or new value.",[13,40]),
("NewestValidCopy","A load returns the valid copy with the newest generation.",[14]),
("OneCopyBad","Each defect of one copy still loads OK with one low warning.",[15,16]),
("BothCopiesBad","Each defect pair completes CORRUPT with size zero and a high warning.",[17,22]),
("NotFound","A load of an unstored record completes NOT_FOUND with a low warning.",[18,22]),
("TagMismatch","A load with another type tag completes TAG_MISMATCH with size zero.",[19,22]),
("BufferTooSmall","A load buffer one byte short completes BUFFER_TOO_SMALL with size zero.",[20,22]),
("FailurePrecedence","CORRUPT is reported before TAG_MISMATCH, and TAG_MISMATCH before BUFFER_TOO_SMALL.",[21]),
("StorageError","Each failing Os call of a store completes STORAGE_ERROR with a high warning.",[23]),
("WriteOnRequest","In ON_REQUEST mode the file is written before the completion call.",[24]),
("WriteOnSchedule","In ON_SCHEDULE mode stores are written and completed only at schedIn.",[25]),
("Superseded","A second store before schedIn completes the first SUPERSEDED.",[26]),
("ModeIgnoresConnection","Each mode behaves the same with schedIn connected and unconnected.",[27]),
("LoadHeldStore","A load of a record with a held store returns the held bytes.",[44,5]),
("LoadHeldStoreChecks","A load from a held store applies the tag and buffer-size checks.",[44,19,20]),
("InvalidRecord","Record numbers at and above the configured count complete INVALID_RECORD.",[28,22]),
("InvalidBuffer","Null-address and zero-size buffers complete INVALID_BUFFER.",[29]),
("TooLarge","Data at the size limit stores; one byte more completes TOO_LARGE.",[30]),
("QueueFull","Requests arriving at a full queue complete BUSY on the caller's thread.",[31,22]),
("EraseRecord","ERASE_RECORD removes both copies of that record only.",[32]),
("EraseAll","ERASE_ALL with the key removes every record of every client.",[33]),
("EraseValidation","Out-of-range ERASE_RECORD and wrong-key ERASE_ALL respond VALIDATION_ERROR.",[34,42]),
("EraseStorageError","A failing remove responds EXECUTION_ERROR with a high warning.",[35]),
("EraseHeldStore","An erase completes the held store of each erased record SUPERSEDED.",[36]),
("EraseQueueFull","Erase commands arriving at a full queue respond BUSY.",[43]),
("Telemetry","The four channels count OK stores, OK loads, failures and held stores.",[37,38]),
("RequestRejected","Each of the six rejection statuses emits one RequestRejected event.",[41]),
("EventLimit","StorageError and RequestRejected stop after 10 and resume after 60 seconds.",[45]),
("Unconfigured","Without configure, stores complete STORAGE_ERROR and loads NOT_FOUND.",[23,18]),
("DirectoryFailure","A directory creation failure is reported once as StorageError MKDIR.",[23]),
("Ping","pingIn is answered on pingOut with the same key.",[]),
("RandomRules","Random requests, faults and restarts agree with a model store; each request completes once.",[3,5,7,13,14,26,44]),
]
s+="\n\n## Tests\n\n| Test | Purpose | Requirements |\n|---|---|---|\n\n## Unit-test list\n\n| Test | Description | Requirements |\n|---|---|---|\n"
for n,d,r in ut:
    assert len(d.split())<=15,(n,len(d.split()))
    s+=f"| {n} | {d} | {', '.join(f'SVC-FCS-{x:03d}' for x in r) or '—'} |\n"
s+="| — | `Svc.ComponentStore` is an FPP interface in `Svc/Interfaces`: verified by inspection. | SVC-FCS-039 |\n"
covered={x for _,_,r in ut for x in r}|{39}
assert covered==set(range(1,46)),set(range(1,46))-covered
s+='\nComponent Development Checklist: [checklist.md](checklist.md)\n'
open(p,'w').write(s)
