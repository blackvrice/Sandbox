# ADR-0261. ENet 소켓은 Windows 의 UDP "연결 재설정" (SIO_UDP_CONNRESET) 을 끈다

- 상태: **Accepted** · 날짜: 2026-12-04 (옆 가지 05f831f — 2026-12-02 — 를 이 가지로, 그때의 번호 0174 는 이 가지에서 GraphicsUI 통합)
- 관련: [ADR-0010](0010-enet-transport.md), [08-NETWORK](../08-NETWORK.md) 2장 (`EnetTransport`)

## 맥락

Windows MSVC Debug 에서 CTest 의 `net_server_probe_smoke` (포트 47791) · `studio_test_session` (47913) 이 "접속 실패: 127.0.0.1:<포트>
(응답 없음)" 으로 떨어졌다. 두 시험 모두 서버와 클라이언트(sbx_net_probe · Studio 의 테스트 클라이언트) 를 **동시에** 띄운다 —
`tests/net/net_smoke.cmake` 는 "probe 는 서버가 늦게 떠도 ENet 이 다시 보낸다" 를 전제한다. Debug 서버의 시작이 느려지면서
클라이언트의 첫 CONNECT 가 서버가 포트를 bind 하기 전에 가는 일이 잦아졌다.

측정 (2026-12-02, Windows 11, 같은 기계):

```text
SandboxServer 먼저 1.5 초 → probe               접속
probe 먼저 2 초 → SandboxServer (probe --timeout 20) 접속 못 함 — 서버는 10 초 동안 떠 있었고 들어온 접속 0
.NET UdpClient: 빈 포트로 한 번 보냄 → 그 포트에 서버 bind → 서버는 받고 답함 → 클라이언트 소켓은 답을 받지 못함 (40 초 · 40 번 재시도)
  같은 소켓에 SIO_UDP_CONNRESET = FALSE 를 먼저 걸면                                              첫 답을 받음
  먼저 보내지 않은 새 소켓                                                                         첫 답을 받음
```

빈 포트로 보낸 UDP 에 돌아온 ICMP port-unreachable 이 그 소켓에 "연결 재설정" 상태를 남기고, 그 뒤 같은 상대가 보낸 답을
소켓이 받지 못한다. ENet 의 `enet_socket_receive` 는 `WSAECONNRESET` 을 "받을 것 없음" 으로 넘기지만 그것으로는 회복하지 않는다
(이 기계에서는 recv 가 오류조차 돌려주지 않았다 — 시간 초과만).

## 결정

`EnetTransport` 가 만드는 ENet 호스트 소켓 (클라이언트 `connect` · 서버 `listen` 둘 다) 에 Windows 에서
`WSAIoctl(SIO_UDP_CONNRESET, FALSE)` 를 건다. 실패해도 무시한다 (서버가 먼저 뜬 경우는 원래대로 된다).

- 서버 소켓도 끈다 — 떠난 클라이언트의 포트로 보낸 마지막 패킷의 ICMP 가 같은 주소에서 다시 들어오는 접속을 막지 않게.
- 코드는 `network/transport/EnetTransport.cpp` 안 (`enet/enet.h` 가 이미 winsock2.h 를 넣는 유일한 파일 — check_includes 의
  `network/transport/` 규칙 그대로, windows.h 는 넣지 않는다). `SIO_UDP_CONNRESET` 은 `<mstcpip.h>` 대신 같은 값을 그 자리에서 정의한다.
- Linux · macOS 는 바꾸지 않는다 — ENet 은 소켓을 `connect()` 하지 않으므로 ICMP 오류가 미연결 UDP 소켓에 보고되지 않는다.

버린 안:

- **ENet 을 고침** (`external/enet` 의 win32.c 에서 소켓을 만들 때) — 서드파티 수정을 들고 다녀야 한다. Transport 한 곳이면 충분하다.
- **클라이언트가 접속 대기 중 소켓을 새로 만들어 다시 접속** — 같은 효과를 더 많은 상태로 낸다.
- **시험이 서버를 먼저 띄우고 기다림** — 시험만 고치고, 서버보다 먼저 켠 실제 클라이언트 (Studio 테스트 세션 · 사람) 는 그대로 깨진다.

## 결과

- 서버보다 먼저 뜬 클라이언트가 ENet 의 다음 CONNECT 재전송 (0.5 · 1 · 2 · 4 초… 간격) 에서 접속한다.
- 회귀 시험: `test_enet` "a client that starts before the server binds still connects" — 빈 포트로 0.7 초 보낸 뒤 서버를 띄운다.
  이 변경 없이 Windows 에서 실패, 있으면 통과.
- 서버 · 클라이언트가 상대가 사라졌음을 ICMP 로 빨리 아는 길은 없다 — 원래도 ENet 이 그것을 쓰지 않았다 (무응답 15 초로 안다).
