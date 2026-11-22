# MCU-SIM-1 verification and review dossier

Date2026-11-22. Status: requirements/test design and document inspection only; **all product scenarios NOT RUN**. Root/API author, network agent and transport agent with architecture peer reviewer. AI review is not independent automotive assessment or standards certification.

## 1. Controlled inputs and evidence

Documents: [SRS](../swe1/mcu-requirements.md), [ICD](../swe1/mcu-interface-contract.md), [PN](../swe1/mcu-network-profile.md), [CAN/ISO-TP](../swe1/mcu-transport-profile.md), [system allocation](../sys2/mcu-communication-addendum.md).
Original implementation fixtures: [config JSON](../swe1/examples/mcu-sim-1.json), [API/CAN vectors](../swe1/examples/mcu-api-vectors.json). These are project-generated examples, not outputs from a working MCU.

Test environment: Ubuntu BBB or Linux reference host with documented kernel/build/architecture,CAN_ISOTP and namespace privileges. Harness creates vcan0/vcan1 and separate A/B/C responders; ADA/RemoteDiag test doubles use authenticated roles. No physical MCU/modem/transceiver needed. Record exactrevision,config,bootUUID,clock/faultseed,rawCANcaptures,APItranscripts,errorcodes,counters,RSS/FDs andexpected/actual. Redact operationaltokens/secrets. Mark unavailablekernelcapability BLOCKED rather than mocktransport success.

## 2. Integration procedures

Each scenario references granular requirements and the detailed MN/V-MTR cases. The healthy timing profile allows known scheduler budget; no claim Internet or physicalbus behavior has been proved.

| ID | Setup/actions | Expected / pass evidence |
|---|---|---|
| MC-01 Capability/setup | Cleanstart;querycapabilities;bindtwointerfaces;thenrepeatwithmissingCAN_ISOTP/unsupportedoption | Correctboot/profile/limits and actualmapping;unsupportedfeature NOT_READY/BLOCKED, no fakePDUs. ExecuteV-MTR-19 andcaptureheaders |
| MC-02 Admission validation | Unknownmajor,malformedhex,length0/4096,badfunctional8bytes,wrongcaller,target/localroute,unknownPN | ExacttypederrorbeforeCANsend;noallocationleak/mutation. Doesnot synthesizeUDSNRC |
| MC-03 Boundedcontrol | StartstalledTX orReadChunk(maxwait1000); concurrentlyinvokecancel/GetState/Release via permittedcontrolrole | Controlmethod≤100ms orprovidedearlierdeadline;readwakesappropriately,nooperation-wideglobalmutex preventscontrol;quarantinestartseparatefromack |
| MC-04 Timingdomains | Beginlifetime1500ms;repeatedreadswait1000;validPDUsarrive;expire;thenreadretaineddata within5s | Lifetime not reset;NO_DATA nonterminal;terminal firstcause fixed;postexpiry reads can drain,afterterminal nextcursorEND_OF_STREAM;retentionexpires not extended |
| MC-05 Beginidempotency | DropBeginsuccessreplyafterTX;queryoperationID/repeatidenticalBegin;thenchangedPDUunder sameID | Samehandle,noextraCANsend;changedcontentID_CONFLICT;unknownoperationdoesnotclaimnevertransmitted;no freshUDSretry |
| MC-06 Multibranch | FunctionalA/B/C plan;failoneRXreservationbeforeTX;separatelyfailbus2sendafterbus1TX | ReservationfailurezeroTX;partialsend explicitlyperbranch withfirstbusTXtimestamp;nohiddenretry/rollback. AllRXarmedbeforeresponse |
| MC-07 Bounds/credits | Receivecomplete4095PDU;read/ACKfirstchunk;holdrest;fillresponsepool;thenACKwholePDU. Separatelyfill32events | Nooverwriteunacked;PDUbytecreditnotfreeduntilallchunksACK;overflowterminateswithreservedterminal,eveneventpoolfull;mem/countersbounded |
| MC-08 Read/ACKretry | LoseReadreply;repeatcursor;loseACKreply;repeatACK;readoldcursor;tryRead/ACKunreadfuturesequence evenifbuffered | Sameunackedrecordbyteidentical;duplicateACKsafe;releasedCURSOR_EXPIRED;futureACKrejected;noCANresend;terminalACKdoesnotextendretention |
| MC-09 Record/source | DecodeprovidedVIN20/pattern4095binaryvectors;interleaveA/CwithsameCANIDdifferentbus;injectRemote-sidewrongoffset/boot/header | Header64andlength/end/sourceexact;Remote rejectsbadAPIrecordanddoesnotreturnfalsecompletePDU. IncludesAPIpartialprefixvskernelincomplete distinction |
| MC-10 Cleanup/restart | Cancelactive/terminal/repeatCancel;Closewithremainingdata;lateframesduringguard,continuouslate>2s;restartMCU | Singleterminalcause,5snotreset;Closedropsownerdata;newmainblockeduntilsafe;channelFAULTafter2s,explicitreinitrequired;newbootinvalidatesoldtokens/handles;noautoUDSreplay |
| MC-11 PN/security | TwoleasesonePN;releaseone;expire/releaseotherwhiletransferactive;faultnetwork;tryRemote releasingADAlease;disconnectowner | Correctsharedholds/no newworkunderrevokedtoken;pin≤32s notretention;faultrevokesepoch;permissiondenied;logsredacted;protected3E80onlyconfiguredvalidcontext |
| MC-12 Resources/soak | Referenceworkload≥10min;1000Begin/closecycles;64leaseoverflow/1024tombstones;slow/noACKclient;clockUTCjump | UserspaceRSS target≤32MiB,noFDgrowth;kernelactualbufferlimitsrecorded;CPUwholeTCU targetmeasuredseparately;capacityrejectpreTX;UTCjumpnotaffectmonotonic;noqueue/recordleak |

Additional required low-level procedures are **MN-01..19** and **V-MTR-01..20** in companion profiles. They include CFsequencewrap,74FC for4095bytes,missingFC/CF,unknownsources,PNambiguousAcquirecancel,renewidempotency,SPRMIBmaintenance,8responderboundary andactualframecaptures. Passing a subset does not claim entire MCU complete.

## 3. Requirements→verification allocation

| System intent | Software scope | Primary evidence |
|---|---|---|
| SYS-MCU-001 | SWE-MCU-001/002/027;SWE-MTR-019 | MC-01,wiretrace+capabilitymatrix |
| SYS-MCU-002 | SWE-MCU-003/009/023;SWE-MNET-003/010;SWE-MTR-013 | MC-03/04,MN-02/07 |
| SYS-MCU-003 | SWE-MCU-005/006/021;SWE-MNET-001..024 | MC-11,MN-01..19 |
| SYS-MCU-004 | SWE-MCU-007..012/022/028;SWE-MTR-001..008/012/017..019 | MC-01/05/06,V-MTR-01..08/12/17..19 |
| SYS-MCU-005 | SWE-MCU-013..018/030;SWE-MTR-009..011/016 | MC-04/07/08/09 |
| SYS-MCU-006 | SWE-MCU-019..021;SWE-MTR-014/018/020 | MC-10/11 |
| SYS-MCU-007 | SWE-MCU-004/009/010/014..020/023..025/029 | MC-03..12,resource/calltimeevidence |
| SYS-MCU-008 | SWE-MCU-004/023..026;SWE-MNET-019/021;SWE-MTR-015 | MC-02/10/11 |

## 4. Peer-review findings and resolutions

- SeparatecompleteISOtpPDU fromMCUAPIchunks;cannotpromiseincompletekernelPDUbytes. APIpartialdelivery is validRemote timeoutresult,notUDSpositive.
- Boundkernelbuffer/sockets explicitly and validate actualconfigured/effective values;incomingoversize mayallocateinkernelbeforeuserspace rejects,so neverclaimRXpreallocationpreflight.
- Read terminal-phase data usingretentiondeadline,notexpiredTX/RXdeadline;afterterminalcursorEND_OF_STREAM.
- Firstterminalcause/timeimmutable;repeatCanceldoesnotappend2ndterminalorresetretention/guard.
- Eventpooloverflow usesreservedterminalreason ifnoeventslot;neverallocatesbeyondpooltosaypoolfull.
- Begin deadlinebounded≤5s andexcludedfromoperationfingerprint;requestretryissameID/noresend,IDreuseafterretentionprohibited. Networktombstone300s andtransfer300s nowconsistent.
- PNpin≤30sactive+2squarantine;resultretention5sdoesnotpinPN. Close/CancelACKnotclaimchannelalreadyquiescent.
- Sourceidentityincludesbus;rawCANIDalonecannotdifferentiateA/C;oldwirelate-response ambiguityafterfixtureguardexplicitlylimited.

## 5. Inspection performed versus not performed

Run `python3 tools/check_specs.py` for local links/uniqueSYS/SWEIDs/PlantUMLenvelopes and `python3 tools/check_mcu_examples.py` for generatedfixtureheaders/chunkreconstruction/CANVIN/4095lengtharithmetic. PlantUMLsource syntax can be checked with localengine, independent of structuralchecker. These checks validate documents/examples only.

Kernelcapabilitybenchmark,threadrace,realMCUtransport,actualPNpowerbehavior,UDSserverexecution andallproductproceduresabove remain NOT RUN. Before coding transport,SWE.2 must confirm viable binding/worker cancellation strategy andkerneloptions;unmetgateisexplicitdesignreview,notreason to silentlyweakencontract. No blockingstakeholderquestion remains for MCU-SIM-1 educationalprofile;externalstandardeditions andhardwarefeasibility remain limitationsonconformance/acceptanceclaims.

## 6. Final document inspection record

2026-11-22: structuralchecker passed179 local links,266 SYS/SWE definition IDs across repo,15 PlantUMLsource envelopes. MCUportion contains74requirements (30SWE-MCU+24SWE-MNET+20SWE-MTR),8systemparent requirements,3newPlantUMLdiagrams. Originalfixture checker passed64byteheaders,20byteVINframe reconstruction,4095bytechunkoffsets/checksum and585CF/74FC arithmetic. LocalPlantUML1.2025.2 syntaxcheck on3MCUsources exited0 (fontcachewarnings only). No MCUdaemon/kernelintegration was executed.

Final architecturepeer review found no remaining mandatory cross-contract contradiction in checked scope. Remaining acceptance gates are explicit environment/kerneloption/accounting,TXconfirmation,cancelresponsiveness,errorcause and8responder/twobus runtime tests; none is markedPass.
