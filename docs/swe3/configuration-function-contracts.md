# ConfigMgr — Function contracts

> **Thay đổi do user chốt — internal IPC:** bỏ authentication/HMAC/credential và role ACL; giữ native caller-session ownership, validation, deadlines, generations và Linux scope. [Profile hiện hành](../architecture/internal-ipc-profile.md) thay các điều khoản Auth nội bộ cũ trong tài liệu này; IDs và lịch sử vẫn giữ để truy vết. TLS/SSH/credential của kết nối external không thuộc thay đổi này.

**Document:** SDD-CFG-FUNC-001. **Version:** 0.1 draft, 2026-12-07, Asia/Saigon.
Đọc từ [SDD-CFG-001](configuration-manager-detailed-design.md). Header là nguồn chuẩn của signatures; tài liệu này định nghĩa intent, pre/postconditions, lỗi và execution cho toàn bộ function groups của declaration skeleton. Business bodies chưa triển khai. Constructors/destructors/copy policy được mô tả chung ở §1; các interfaces dùng cùng contract với concrete adapter/manager tương ứng, không nhân bản mỗi method cho từng lớp.

## 1. Quy tắc chung

**Mục đích.** Giúp người implement biết function được phép làm gì, ai được gọi nó và khi nào kết quả đáng tin.

- Constructor lưu/chuyển dependency và khởi tạo private state; không phát RPC, chạy callback hoặc nhận workload trước khi graph hoàn chỉnh. Dependency references và shared Endpoint phải sống lâu hơn object sử dụng. Ownership của unique_ptr storage backend chuyển đúng một lần sang worker.
- Destructor hoàn tất cleanup theo lifetime đã được host drain; không chờ vô hạn, join chính executor của mình hoặc biến destruction thành mutation/flush guarantee. Abrupt kill không bảo đảm destructor chạy. Concrete pImpl/destructor hiện chỉ declaration; chưa có cleanup implementation.
- Root/provider methods chạy trên RPC executor, root HandleMainEvent trên MainLooper, backend methods trên StorageLooper. Context/scope/byte budgets được kiểm tra trước effect. Callback gửi ra ngoài hoặc việc đợi future không diễn ra khi giữ state/publication lock.
- Result<T> thành công chứa T có nội dung hợp lệ. Status thành công chỉ xác nhận tác vụ cục bộ được mô tả, không tự chứng minh owner đã apply, dữ liệu đã durable hoặc process đã exit. Error.safe_reason không chứa secret plaintext hoặc raw credential.
- Numeric overflow, invalid enum/value shape, unsupported schema/clock và stale generation phải bị reject; không wrap revision/sequence hoặc tạo lineage/session mới ngầm. Các header đang mô tả shape, chưa thực hiện validation này.
- Scope interpretation là working binding rule: owners/keys rõ ràng chọn phạm vi tương ứng; cả hai rỗng nghĩa là các entry caller được phép đọc/theo dõi, không cấp thêm quyền. Explicit requested entry không có quyền thì reject toàn request; unknown key hoặc unsupported owner phải có typed error. Exact authorization mapping vẫn IPC-001/CP-003.
- Public timeout phải hữu hạn và hợp lệ; zero/default không tự nghĩa unlimited. RpcTimeout/Disconnected chỉ là transport observation, đặc biệt không chứng minh mutation chưa commit. Caller giữ operation identity để query/reconcile.

Working scope normalization: owner selectors và owner của các key selectors hợp thành owner set. GetConfig/Observe trả full authorized owner snapshot cho set đó, không biến key filter thành partial activation unit. GetCatalog có thể lọc parameter metadata theo selectors; sensitivity/redaction vẫn áp dụng. Nếu quyền không đủ để đọc owner snapshot thì reject, không giả snapshot bị cắt field vẫn là full target. Exact normalized scope/codec được kiểm chứng ở SD-CFG-01/02.

## 2. Tám API chung cho client, provider và root

Contract dưới áp dụng cho IConfigMgr, ConfigMgrProxy và cặp IConfigProvider/ConfigMgr. Provider thêm trusted context; Proxy thêm encoding, local listener registry và transport errors. Không gửi principal/session authority như một tham số public có thể tự khai.

| Function | Input / điều kiện gọi | Kết quả và tác động được phép | Lỗi / giới hạn |
|---|---|---|---|
| GetCatalog | READ scope hợp lệ; trusted catalog đã load | Catalog/version/metadata đã lọc theo quyền, immutable read; không cần owner online | AUTH_DENIED, CATALOG_UNSUPPORTED hoặc local-not-ready; không đợi owner đăng ký schema |
| GetConfig | READ scope, store recovered và view authority hợp lệ | Coherent committed desired + actual/absence/confidence/reason/as_of cho scope; không thay state | STORE_NOT_READY khi chưa có authoritative snapshot; owner offline không làm mất desired; không echo desired thành actual |
| ValidateChange | Authorized draft và baseline được khai báo; catalog sẵn sàng | Report Valid/Invalid/PendingOwner với evaluated revision và field issues; không commit/reserve revision | Invalid data là report có issues; auth/not-ready/context lỗi có thể là outer ConfigError. Baseline không khớp phải nêu conflict, không âm thầm coi đây là reservation |
| ProposeChange | WRITE cho mọi affected owner; immutable request/store/catalog/clock/context hợp lệ | Retained retry/join hoặc một operation mới; success là durable CommitReceipt với pinned owner targets | Validation/CAS/resource/admission errors trước commit; OUTCOME_UNKNOWN khi effect chưa xác định. Không đợi apply, không rollback vì caller timeout |
| GetChangeResult | Quyền query operation identity đã bind principal/store | Immutable receipt nếu còn cùng current observation của pinned target set; as_of chỉ thời điểm đọc | HISTORY_EXPIRED/RESULT_NOT_KNOWN không là bằng chứng no effect; không tự submit lại operation |
| ObserveConfigChange | OBSERVE scope; local listener đã được cài trong client binding; valid peer route | Token và optional report session; initial full snapshot cùng successor stream có ordering/resync, event một chiều | STORE_NOT_READY/AUTH_DENIED/CONFIG_BUSY hoặc reconcile error; registration reply và callback có thể race. Không APPLIED từ notify success |
| UnobserveConfigChange | Token thuộc caller/peer/current manager context | Ngừng schedule delivery mới cho registration, retire mapping theo drain policy | Foreign/old token không tác động registration khác; reply không bảo đảm callback đã bắt đầu được hủy. Duplicate cleanup cùng registration là no-effect, không hủy binding mới |
| ReportApplied | REPORT scope; participating owner/current session; report sequence/reference hợp lệ | ReportReceipt xác nhận tiếp nhận, tracker cập nhật actual/attempt fact đúng target; desired không đổi | STALE_REPORT/OWNER_IDENTITY_MISMATCH/RECONCILE_REQUIRED; non-participating owner không bị mặc định APPLIED. Report ACK không là disk receipt |

### IConfigListenMgr.onConfigChanged

**Mục đích.** Chuyển full latest config view từ binding tới business của consumer.

Consumer nhận event trên callback executor của binding hoặc handler mà consumer tự chọn; function không có return value xác nhận business apply. Listener phải kiểm tra current subscription/session/target trước dùng. Consumer có thể apply/skip/re-read theo spec owner; confirm cần thiết đi qua ReportApplied riêng. Binding cách ly callback exception khỏi I/O dispatch và giải phóng event accounting đúng một lần; không giữ Config registry lock khi gọi listener.

## 3. Root ConfigMgr

**Mục đích.** Sở hữu graph component, phối hợp API/lifecycle và ghép read view có căn cứ; manager con giữ business của mình.

| Function | Điều kiện / input | Postcondition / luồng gọi | Lỗi / execution |
|---|---|---|---|
| Start | StartOptions/limits/catalog/store paths hợp lệ; host runtime đã dựng | Dựng managers, load catalog, recover store, publish readiness và đăng ký events khi dependency cho phép; initial mutation gate đóng | Lỗi init giữ error/readiness rõ; không tự fresh-provision. Gọi từ host context có thể điều phối async recovery, không block MainLooper chờ chính nó |
| ProvisionFreshStore | Verified provisioning authority + durable fresh marker, trước normal workload | Worker/backend tạo R0 trusted defaults nguyên tử; install recovered state nếu durable-confirmed | Missing path đơn lẻ không đủ; existing lineage không reset; fail giữ STORE_NOT_READY |
| HandleMainEvent | MainEvent được copy/owned vào MainLooper, đúng generation | Dispatch tới lifecycle/timer/peer/storage handler; không nhận RPC business ở đây | Stale generation bị ignore/resync theo event type; không thực hiện blocking disk/RPC |
| BeginStop | Valid accepted StopContext hoặc host đang xử lý current stop intent | Đóng new mutation admission, bắt đầu bounded drain giữ original stop identity/deadline | Không tạo budget mới hoặc đợi owner apply; timer/main handler tiếp tục tiến triển |
| FinishStop | Stop context cũ không bị reset; gọi từ host/safe completion context | Đóng subscriptions/bindings, hoàn tất/drain refs rồi đóng worker/runtime theo supported model | Deadline hết không tự chứng minh flush/exit; outside supervisor giữ enforcement. Không gọi để join chính handler thread |
| ComposeView | Authorized scope, current recovered store và tracker context | Ghép một view có coherent publication boundary, target/actual refs và observation stamp | STORE_NOT_READY hoặc reconcile reason; không ghép hai mutable reads rồi giả atomic view |
| ComposeViewForSnapshot | Scope + captured immutable snapshot còn cùng supported lineage | Ghép initial/read view pinned đúng snapshot được capture, giữ actual fact/ref riêng | Không đổi snapshot sang current target mới trong khi vẫn gắn revision cũ; view callback không chạy dưới registry/fence lock |
| HandleLifecycleGate | Current authenticated authority generation/control epoch | Update AdmissionGate; RUNNING chỉ mở khi prerequisites hợp lệ; UNKNOWN đóng mutation; accepted stop giữ latch/context | Old-generation RUNNING không mở lại stop đã latched; UNKNOWN không tự phát sinh stop intent |
| HandleTimer | Timer ID/current manager instance hợp lệ | Thực hiện timeout/watchdog/internal maintenance intent tương ứng hoặc schedule work phù hợp | Không giả watchdog chạy trên MainLooper phát hiện được MainLooper đang treo; independent liveness proof còn integration work |
| HandlePeerDisconnected | Peer session bị đóng được framework xác nhận | Retire Sub registrations và Tracker current confidence; giữ desired/receipt | Event cho session cũ không hủy session mới; mất peer không xóa durable state |
| HandleStorageStateChanged | Event thuộc current manager instance | Cập nhật store readiness/admission reason và yêu cầu recovery khi cần | ready=true không tự vượt Lifecycle gate hoặc biến uncertain candidate thành committed |

Tám provider API methods dùng §2 và authorize trước delegation. GetConfig gọi Store/Tracker qua ComposeView; GetChangeResult dùng Store.GetOperation rồi Tracker.ProjectChange. Root không tự apply/reset owner hoặc resolve secret.

## 4. ConfigInputMgr

**Mục đích.** Tiếp nhận external subscribed events rồi chuyển chúng vào handler root.

| Function | Điều kiện / input | Kết quả / effect | Lỗi / execution |
|---|---|---|---|
| Start | Strong owner của InputMgr đã tồn tại; weak self còn hợp lệ; event source/main executor sống | Đăng ký weak sink và bắt đầu nhận initial/current authority events | Subscribe fail giữ mutation UNKNOWN; không default RUNNING hoặc giả đã nhận snapshot |
| OnMainEvent | Callback từ event source, có thể ở executor khác | Copy event và post bounded main task cho root handler | Không retain reference vào callback stack, không xử lý RPC tại đây. Post fail phải đóng effective confidence/resync, không silently giữ stale RUNNING |
| StopAndDrain | DrainBudget cùng clock domain, host còn giữ root/input/runtime | Unsubscribe và dừng callbacks mới, chờ/kiểm tra retained callbacks trong budget | No new stop intent từ cleanup budget; weak sink hết hạn không được gọi root; không block executor cần để drain |

## 5. ConfigValidateMgr

**Mục đích.** Giữ trusted catalog và kiểm tra full candidate trước persist.

| Function | Điều kiện / input | Kết quả / effect | Lỗi / giới hạn |
|---|---|---|---|
| LoadCatalog | Trusted deployed path, chưa nhận workload phụ thuộc catalog | Load/validate schema/defaults/rules rồi publish immutable catalog | Unsupported/missing validator rule/default invalid làm catalog NOT_READY; không runtime schema registration từ owner |
| GetCatalog | Catalog ready, scope đã authorize ở root | Immutable catalog view đúng scope | Không lộ entries bị cấm hoặc trả empty-success để che load failure |
| ValidateChange | Draft + committed baseline pinned | ValidationReport trên full merged candidate; không mutate store | Duplicate/unknown/type/range/cross-field issue giữ rõ; owner check bắt buộc chưa có thì PendingOwner |
| BuildCandidate | Verified context, request và baseline cùng store/catalog | CandidateChange owned, bind authenticated principal và canonical fingerprint của immutable envelope | Chỉ thành công khi đủ checks; output vẫn là candidate, chưa authoritative desired |
| ValidateTypesAndRanges | Patch còn nguyên duplicate entries | Kiểm tra key/type/null/range/declared format và byte/character constraints | Không coercion bool/string/float, không map mất duplicate trước validate |
| ValidateCrossFields | Full merged snapshot | Kiểm tra mọi declarative relationship cần cho affected owners | Một lỗi reject toàn candidate; không chỉ xét fields có trong patch |
| ValidateOwnerRules | Full candidate và deployed owner-check contract | Static-only đủ thì valid; mandatory dynamic proof đủ thì tiếp tục | Thiếu required proof trả OWNER_VALIDATION_REQUIRED/pending; không mở network để kiểm tra URI reachability hoặc dereference secret |

Trong increment declaration-only chưa có validator registry, fingerprint algorithm hoặc actual dynamic owner API; đây là intent contract để triển khai sau.

## 6. ConfigStoreMgr và AdmissionGate

**Mục đích.** Quản lý committed snapshot/operation ledger, đảm bảo một mutation có một durable outcome và publication order.

| Function | Điều kiện / input | Postcondition / effect | Lỗi / execution |
|---|---|---|---|
| InstallRecoveredState | Backend recovery/provisioning đã xác nhận coherent snapshot+receipts | Install đúng store/revision/history; dữ liệu cũ không thành new revision vì restart | Unsupported/corrupt/incomplete state giữ NOT_READY; không fill defaults |
| ReadCommitted | Scope đã authorize, store ready | Shared immutable snapshot có authoritative revision | Không trả candidate hoặc lấy DB connection dùng trực tiếp từ RPC thread |
| ProposeChange | Trusted context/request; xem §2 | Lookup identity, build candidate, reserve budgets, submit worker, publish confirmed result | Exact retry không write lần hai; chỉ RPC worker được đợi storage future, có budget và không giữ state lock |
| GetOperation | Query identity + authorized context | Retained/in-flight hoặc durable history record, không thay immutable outcome | History absent/expired là explicit uncertainty; actual summary bổ sung ở tracker, không lấy current desired thay pinned target |
| AttachObserverAndCapture | Valid reserved subscription và scope | Attach dưới cùng order authority với commit, capture target snapshot; initial pending buffer giữ successor updates | Fail phải cancel reservation; không gọi transport/view callback trong fence |
| BeginDrain | StopContext giữ nguyên accepted deadline | Chặn fresh work phối hợp gate/writer; tách queued-unadmitted khỏi already-admitted | Không hủy/rollback work đã admitted hoặc kéo dài stop để đợi disk |
| LookupRetainedOrInFlight | Auth/store/content binding đã kiểm tra | Exact match trả/join record; ID conflict reject trước effect | RESULT_NOT_KNOWN không tự đủ điều kiện fresh admission; vẫn kiểm tra clock/expiry/recovery authority |
| PublishCommitted | Receipt + owned candidate/canonical snapshot của đúng transaction | Công bố committed revision và sắp notification theo cùng publication boundary | Không publish uncertain result, không thay owner revision/digest không bị tác động, không giữ lock khi gọi ra ngoài |

| AdmissionGate function | Contract |
|---|---|
| Update | Nhận current LifecycleGate, validate generation/epoch và atomic update admission authority; không mở accepted stop từ old RUNNING |
| Admit | Worker kiểm tra caller clock/not_after/current gate và reserve admission marker cho đúng operation; thành công trả ticket trước write transaction. Không thay backend CAS hoặc đánh dấu disk committed |
| CloseForNewMutations | Đóng fresh admissions nhất quán với writer checks; không revoke operation đã admitted hoặc cấm đọc/query retained receipts |

## 7. ConfigSubMgr

**Mục đích.** Cấp initial/latest state, quản lý callback lifetime và phục hồi sau gap/disconnect.

| Function | Điều kiện / input | Kết quả / effect | Lỗi / giới hạn |
|---|---|---|---|
| Reserve | Authorized scope/verified listener route; optional valid report session | Reserve token/bytes với trạng thái pending initial | Chưa schedule usable stream trước initial capture/install; reject capacity trước effect ngoài registration |
| InstallInitial | Token còn current, initial view pinned đúng captured snapshot | Đặt initial full view trước dispatch successors; pending latest có thể coalesce theo declared policy | Không mất update tới giữa capture/install; invalid token cancel/resync |
| CancelReservation | Token của reservation cần rollback cục bộ | Retire registration chưa complete và release accounting khi không còn retained work | Không rollback config/session mới khác; phối hợp root retire report session khi thích hợp |
| OnCommitted | Immutable snapshot durable, publication order đã xác định | Đánh dấu latest notification cho affected scopes, giữ bounded queue/coalescing | Không yêu cầu gửi mọi intermediate target hoặc block commit đợi consumer |
| OnOwnerFactsChanged | Owner có current projection thay đổi | Làm mới read/observe facts theo authorized view_source | Không biến observation thành config commit/revision mới |
| Unobserve | Trusted caller và token | Dừng scheduling, retire mapping theo caller/session context | Foreign/retired generation không tác động current subscription; in-flight callback được xử lý theo drain policy |
| OnPeerDisconnected | Exact peer session đã mất | Retire registrations của session đó, release resources sau work đang giữ | Không hủy registrations thuộc replacement session |
| BeginDrain | Accepted stop, original remaining budget | Đóng registration mới ở final-stop phase và drain latest work có khả năng hoàn tất | Không hứa mọi observer nhận final event hoặc apply trước stop |
| DrainCallbacks | Cleanup deadline, không giữ registry lock | Hoàn tất/dừng work theo supported model trước destruction hoặc báo incomplete | Không join chính callback executor hoặc giải phóng target còn callback đang dùng |
| DispatchLatest | Current registration còn active/initial ordering hợp lệ | Capture owned payload/route rồi gọi transport ngoài lock | Transport failure retire/resync theo contract; không thay durable receipt hoặc owner apply result |

view_source được gọi ngoài registry/publication lock. Resolver phải tạo coherent view; pending delivery không được vượt manager instance hoặc target fence. Unobserve receipt không là cancellation guarantee cho callback đã chạy.

## 8. ConfigApplyStatusMgr

**Mục đích.** Theo dõi owner facts cho những cấu hình có confirmation policy, tách khỏi desired persistence.

| Function | Điều kiện / input | Kết quả / effect | Lỗi / giới hạn |
|---|---|---|---|
| OpenSession | Authorized OwnerHello, catalog và current supported store; participating owner | New reconcile session bind manager/owner instance/peer và store context | Không tự LIVE/APPLIED từ handshake hoặc OwnerHello; unsupported/non-participating report policy không được giả confirm |
| RetireSession | Exact session cần đóng hoặc registration fail | Invalidate session và current confidence của session đó, giữ historical fact nếu có | Không retire replacement session từ stale cleanup |
| AcceptReport | Root đã authorize; session/sequence/store/digest/data shape hợp lệ | Update actual/attempt fact, trả ReportReceipt | Không sửa desired; old-target valid report không mark current target; side effects partial/unknown không giả old actual vẫn LIVE |
| ReadOwnerViews | Authorized read scope | OwnerView với TrackingMode và observation/absence đúng confidence | NOT_TRACKED khác UNKNOWN; không dựng actual từ current desired |
| ProjectChange | Store ChangeResult có pinned affected owner targets | Ghép current facts/summary/as_of cho đúng pinned set, giữ receipt bất biến | Current desired mới không đổi operation target; không global apply transaction |
| OnPeerDisconnected | Exact authenticated peer session bị mất | Current LIVE thành UNKNOWN, last report historical | Không xóa desired/store/receipts hoặc dùng stale event retire new session |
| InvalidateAllSessions | Manager replacement/restart context | Retire old sessions, giữ last-known historical evidence nếu được giữ hợp lệ | New manager không mặc định restore actual LIVE từ disk hoặc string instance ID |
| ValidateSessionAndSequence | Report + trusted context | Kiểm tra session binding, monotonic sequence, supported lineage/catalog/ref | Duplicate/lùi/old session không refresh liveness; overflow cần reconcile, không wrap |

## 9. StorageWorker và backend

**Mục đích.** Tách blocking storage khỏi MainLooper, giữ backend connection ở một execution context.

| Worker function | Contract |
|---|---|
| OpenAndRecover | Copy/own options, post storage job; future chứa coherent recovery hoặc typed failure. Không giữ reference tới RPC stack |
| Provision | Owned trusted options/catalog/context, explicit fresh authority; future chỉ success sau atomic durable R0. Không dùng missing-file fallback |
| Submit | Copy/own CommitWork, reserve count/byte budget trước enqueue; future hoàn tất đúng một lần với StorageCommitOutcome |
| ExecuteCommit | Chạy trên StorageLooper, acquire admission qua gate rồi backend.Commit; giải phóng accounting/promise đúng một lần cả khi lỗi/exception |
| ReadReceipt | Storage job tra principal/store/operation; optional-empty nghĩa absent retained evidence, không chứng minh no effect |
| CloseAfterDrain | Dừng new jobs, hoàn tất/reconcile jobs giữ reference trong DrainBudget, đóng backend trên storage context khi an toàn. Không block cùng context để chờ chính job đó |

| Backend interface / SqliteConfigStorage function | Contract |
|---|---|
| Open | Kiểm tra path/options/version/quota và mở backend theo trusted deployment; không tự cấp fresh-store authority |
| Recover | Xác nhận coherent config/revisions/receipts và supported format; failure giữ NOT_READY, không invent R0 |
| Provision | Chỉ context fresh-install được xác thực, defaults đủ/valid; atomic store_id/R0/metadata/source/targets. Existing lineage không reset |
| Commit | Recheck expected revision trong cùng write transaction với config/receipt. CommitReceipt chỉ sau confirmed durability; DefinitiveNoCommit có evidence; UncertainCommit không bị ép thành failure chắc chắn |
| ReadReceipt | Tra durable receipt theo operation identity/authorized principal; không sửa revision/history hoặc tự replay |
| Close | Chạy trên owning storage context, chỉ giải phóng connection khi không còn job dùng nó; không hứa việc close chứng minh mọi power-loss durability model |

Post rejection phải tạo terminal completion phù hợp trước effect; không trả một future không bao giờ được fulfill. Caller bỏ đợi không hủy future owner/job hoặc undo admission. SQLite journal/synchronous/quota/no-op format vẫn là explicit deferred design trước backend business implementation.

## 10. Codec, Stub và transport/runtime adapters

### ConfigCodec và ConfigMgrStub

| Function | Contract |
|---|---|
| EncodeRequest / DecodeRequest | Match ConfigMethod với đúng DecodedRequest alternative; validate schema/length/enum/duplicate preservation. Không cast enum ordinal thành stable wire ID |
| EncodeReply / DecodeReply | Match method và reply type; preserve typed business/transport errors, operation/target refs và safe reason. Không success khi payload malformed |
| EncodeNotification / DecodeNotification | Full authorized view + token/generation/sequence, finite byte bounds; không chứa raw pointer hoặc secret plaintext |
| IServerContextVerifier.Verify | Lấy trusted principal/peer/clock/deadline từ binding evidence do framework cấp; failure trước provider effect. Handle không phải credential hoặc owner claim do request tự khai |
| ConfigMgrStub.Invoke | Verify evidence, decode request, Dispatch, encode outcome trong budget/lifetime được binding giữ; không chạy blocking I/O executor |
| ConfigMgrStub.Dispatch | Chọn đúng provider method/typed payload, dựng server Observe route từ trusted peer; reject method/payload mismatch trước gọi business |

### Binding adapters và các abstract ports tương ứng

| Function group | Contract / completion boundary |
|---|---|
| IConfigClientBinding / SocketConfigClientBinding.Call | Dùng shared process Endpoint để resolve/call; RPC timeout có local outcome, không tự retry mutation. Preserve correlation/generation/error mapping của framework |
| RegisterLocalListener | Cài listener strong ownership trước Observe RPC, trả opaque local binding ID; không gửi object pointer qua wire |
| RetireLocalListener | Dừng new local delivery, drop stale token/generation rồi drain retained callbacks trong call budget; không hủy object đang bị callback dùng |
| SocketConfigServerBinding.Register | Bind local typed adapter và registry/discovery theo trusted policy; readiness/admission phụ thuộc root, không quảng bá success trước binding hợp lệ |
| CloseAdmissionAndDrain / Unregister | Chặn ingress mới rồi bounded drain invocation references trước unbind/close; unbind không tự cancel implementation đã dispatch |
| IExecutionContext / SocketLooperExecutor.Post | Success nghĩa bounded enqueue vào existing Looper, không chạy inline trên submitter thread. Reject trước effect nếu capacity/lifetime đóng; owned callable không chứa dangling stack reference |
| SocketLooperExecutor.CloseAdmissionAndDrain | Dừng post mới và drain owned tasks/Handler targets theo deadline từ safe caller; không hủy queue/target còn work giữ |
| ConfigTimerBinding.Schedule | Tạo timer ID trong current manager generation; tới hạn post TimerExpired lên main execution context, không chạy blocking business trong timer callback |
| ConfigTimerBinding.Cancel | Ngừng phát timer mới cho exact ID; event đã queued vẫn cần generation/ID fence tại root |
| ConfigTimerBinding.StopAndDrain | Retire timers và callbacks trong DrainBudget trước root destruction; không tạo stop intent hoặc reset deadline |
| INotificationTransport / SocketNotificationTransport.Send | Handoff/write theo supported binding boundary tới verified route, không owner delivery/apply ACK. Failure không undo committed config |
| INotificationTransport / SocketNotificationTransport.Drain | Bounded cleanup retained outbound references; không chờ consumer apply hoặc bảo đảm final network event |
| IPlatformEventSource / SocketPlatformEventSource.Subscribe | Đăng ký weak sink và current authority snapshot/successors; không dùng cached RUNNING chưa xác thực làm initial truth |
| UnsubscribeAndDrain | Ngừng new callbacks và drain retained sink tasks trong budget; current root/input còn sống tới boundary này |
| native caller-session association.Authorize | Operation/action/scope kiểm tra trên verified principal/session, distinct READ/WRITE/REPORT rights; failure trước effect |

Source framework đã checkout ở sourceCode/binderSocket theo user ngày 2026-12-14; các adapters này chưa include/link native framework hoặc sửa core source. Required native Handler bridge, endpoint registry authentication, dispatch policy và quotas/drain tiếp tục cần implementation/evidence khi làm template/binding của service cụ thể theo deferred register trong SDD chính.

## 11. Phạm vi hoàn thiện spec và phần triển khai sau

Bộ function contracts bao phủ tất cả operations/helpers có ý nghĩa của 15 declaration headers; constructors/destructors/deleted-copy policy theo §1. Nó không khẳng định business algorithm, private Impl layout, codec/digest hoặc SQL đã triển khai. Header/signature đổi phải cập nhật contract cùng trace; business behavior đổi phải đối chiếu SWE.1.

Verification inputs nằm trong [review/evidence record](../verification/configuration-swe3-review.md), không đặt test procedures trong từng function contract. Các pending choices và supported failure models được ghi rõ trong SDD chính; không coi chữ draft là cho phép bỏ qua durable/identity/lifetime invariants.
