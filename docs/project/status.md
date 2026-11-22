# Project status

Cập nhật:2026-11-22,Asia/Saigon.

## Current working state

- Repo Thanhnt-64/tcu-platform, branch project-setup, PR#1; master chưa merge.
- Đã push bộ SYS.1/2/3 draft và revised reusable business platform: một business service/process, app tách riêng, adapter giả lập. User đồng ý hướng SYS.3, không suy diễn mọi implementation đã verified.
- SWE.1 có [ADA](../swe1/ada-requirements.md), [RemoteDiag](../swe1/remote-diagnostic-requirements.md), [Diagnostic local](../swe1/diagnostic-requirements.md) và [MCU](../swe1/mcu-requirements.md); [reading index](../swe1/README.md).
- RemoteDiag standalone artifact được bổ sung sau khi user chỉ ra missing file; trước đó nó chỉ có agreement/proposal, không được tiếp tục gọi là đã có SRS riêng.
- Current diagnostic architecture: CLI→ADA→RemoteDiag→Diagnostic(local server) hoặc MCU→external simulator. ADA resolveconfig/policy/validation; Remote routes/chunkassembly/timers; MCU PN/CAN/ISO-TP/wirematching. No diagnostic MQTT job workflow mặc định.
- MCU package có SRS/ICD/PN/transport,originalJSONvectors,3PlantUML; profilefeasibility/runtime tests chưa chạy.
- UDS reference ISO14229-1:2013 user supplied; PDF/extractedtext outsideGit. ISO14229-2/transportedition conformance evidence còn thiếu, không giả fullISOcompliance.

## Gates and next steps

1. Review [deferred decisions](../proposals/diagnostic/open-points.md), đặc biệt ADA–Remote pending/continuation/timer DP009, functionaloperation policies DP005/006 vàglobalallocationDP013 trước baseline/affectedcode.
2. Multiindependentcaller/Ethernet extension DP015 user tạm defer; không tự chọn multithreading/business scope.
3. Inventory Ubuntu/kernel trênBBB trước MCU capability tests: SocketCAN/ISO-TP/options/TXconfirmation/cancel; benchmark resource targets chưa chứng minh.
4. Sang SWE.2 theo slice sau khi relatedrequirementgates đủ rõ; không bắt đầu bằng class/thread/framework trước contract.

## Git agreement

Một commit mới mỗi đợt push; amend/squash chỉ phần local chưa push. Không rewrite lịch sử đã chia sẻ. Push/merge theo user authorization; lần bổ sung RemoteDiag này hoàn tất phạm vi pushRemote+Diag user đã yêu cầu. Chưa merge master, chưa tagrelease/baseline. Xem [activity log](activity-log.md) để đọc lịch sử.
