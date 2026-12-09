# 19. GenesyraScript (v0.3)

> **규범 문서.** 게임 스크립트 언어 GenesyraScript — TypeScript 의 엄격한 부분집합 — 와 그 컴파일러 · 바이트코드 · VM · Host API ·
> 스크립트 컴포넌트 · 시스템 · 도구. 상태는 0장 (v0.3 ✅ 0.3.0 — 2026-10-27, [릴리스 노트](releases/v0.3.0.md)).
> 결정: [ADR-0056](adr/0056-sandboxscript-language-subset-own-compiler-no-gc.md) (언어 · D-01), [ADR-0057](adr/0057-host-api-single-definition-cpp-table-sdk-generated.md)
> (Host API · D-04), [ADR-0058](adr/0058-bytecode-register-machine-typed-registers-verifier.md) (바이트코드), ADR-0059~0061 (컴포넌트),
> ADR-0062~0064 (시스템), ADR-0065 · 0066 (도구 · 오버레이), ADR-0067 · 0068 (클라이언트 스크립트 · 프로파일), ADR-0069 · 0070 (데모 · 보호). 계획: [18-PLATFORM](18-PLATFORM.md) 6.2. 결정론은 [04-DETERMINISM](04-DETERMINISM.md) 이 이 문서보다 우선한다.

---

## 0. 상태

| 단계                                   | 상태                  | 소스 · 시험                                                            |
|----------------------------------------|-----------------------|------------------------------------------------------------------------|
| 낱말 (렉서) · 문법 (파서 → AST) · 진단 | 구현 (v0.3 M1-T1)     | `script/lang/` Lexer · Parser · Ast · Diagnostic, unit_script          |
| 이름 · 타입 검사 (5 · 11장)            | 구현 (v0.3 M1-T2)     | `script/lang/` Types · Checker, unit_script (test_checker)             |
| Host API 표 (10장)                     | 첫 항목 (v0.3 M1-T2)  | `script/api/HostApi` — ctx.tick · ctx.log, 지문                        |
| 코드 생성 · 바이트코드 · 검증기 (12장) | 구현 (v0.3 M1-T3)     | `script/lang/Codegen`, `script/vm/` Bytecode · Verifier, ADR-0058      |
| VM 인터프리터 (6 · 13장)               | 구현 (v0.3 M2-T1)     | `script/vm/` Interpreter · Numbers, unit_script (test_vm)              |
| Host 바인딩 (엔진) · d.ts (14장)       | 구현 (v0.3 M2-T2)     | `core/script/ScriptHost`, `script/sdk/SdkGenerator`, `sdk/sandbox.d.ts` |
| 스크립트 컴포넌트 (15장)               | 정의 · 카탈로그 (M3-T1) · 콘텐츠 로드 (M3-T2) · 세이브 마이그레이션 (M3-T4, ADR-0061) | `script/api/ComponentSchema`, `core/ecs/DynamicComponent`, `core/script/ScriptComponents`, `core/content/ContentLoader`, ADR-0059 |
| 컴포넌트 읽기 · 질의 · 쓰기 (16장)     | 구현 (v0.3 M3-T3)     | Host 표 ctx.read · has · query · write, LOADK (.sbc 형식 2), `core/script/ScriptHost`, ADR-0060 |
| 스크립트 시스템 (17장)                 | 구현 (v0.3 M4-T1)     | defineSystem (검사기), 시스템 표 (.sbc 형식 3), `core/script/ScriptSystemAdapter` (단계 16b), ADR-0062 |
| 시스템 콜백 · 이벤트 (18장)            | 구현 (v0.3 M4-T2)     | onStart · onStop · onEvent, `script/api/SystemEvents`, .sbc 형식 4, `core/simulation/SimulationScripts` (단계 17d), ADR-0063 |
| 예산 · 트랩 정책 · 통계 (19장)         | 구현 (v0.3 M4-T3)     | `core/script/ScriptSystemAdapter` (틱 연료 · 끄기 · 상태 · 통계), vm::Limits::maxHostCalls, ScriptHost 로그 상한, ADR-0064 |
| 스크립트 오버레이 · 에디터 (20장)      | 구현 (v0.3 M5-T2)     | 오버레이 종류 Script (프로토콜 13), 로더의 다시 컴파일 · V11, `editor/ui/ContentPanel` 스크립트, ADR-0066 |
| 클라이언트 스크립트 (21장)             | 최소 (v0.3 M5-T3)     | domain "client" · onUpdate, Host 표 client.*, .sbc 형식 5, `core/script/ClientScriptHost` · `ClientScriptSystems`, `apps/client/ui/ScriptPanel`, ADR-0067 |
| 보호 시험 · 벤치 (24장)                | 구현 (v0.3 M6-T2)     | 나쁜 스크립트 = 흔적 없음 (해시), 바이트코드 변형 퍼즈, 검증기의 엔진 이름공간 거절, sbx_bench script.regen, ADR-0070 |
| 데모 samples/mana_regen (23장)         | 구현 (v0.3 M6-T1)     | 컴포넌트 · server 시스템 둘 · client 시스템 · 행동 eco.energize, CTest sample_mana_regen, unit_core test_mana_regen_sample, ADR-0069 |
| 표준 라이브러리 (25장)                 | M8-T2 ✅ 내장 표 · INTR · T \| undefined · Array 메서드, M8-T3 ✅ 함수 참조 · 캡처 없는 화살표 · 콜백 메서드, M8-T4 ✅ Map · Set, M8-T5 ✅ "sandbox" 컬렉션 (.sbc 형식 9), M8-T6 ✅ 알고리즘 · 수학 · vec2, M8-T7 ✅ Graph, M8-T8 ✅ 엔진 질의 · 경로 요청, M8-T9 ✅ 예제 samples/stdlib_tour · 벤치 script.stdlib · 안내 docs/tutorials/stdlib.md — 25 장의 [계획] 줄 밖은 모두 있음 | ADR-0085 — VM 내장 표 · 컬렉션 · 콜백 · 그래프 · 엔진 API, 태스크마다 25장에 ✅ |
| 스크립트 프로파일 (22장)               | 구현 (v0.3 M5-T4)     | `core/script/ScriptClock` (주입한 진단 시계), ServerStats 스크립트 표 (프로토콜 14), "스크립트 프로파일" 패널, ADR-0068 |

규칙 하나: **GenesyraScript 가 받는 파일은 SDK 의 `sandbox.d.ts` 와 함께 `tsc --strict` 도 받고, 뜻이 같다.** 거꾸로는 아니다 —
TS 가 받지만 GenesyraScript 가 거절하는 문법은 S3xx 로 이유와 대안을 말한다 (4장).

## 1. 파일 · 모듈

```text
자리       콘텐츠 팩의 scripts/**/*.ts (UTF-8, BOM 있어도 됨, ≤ 4 MiB — kMaxSourceBytes). 파일 하나 = 모듈 하나
최상위     선언만: import · export · function · const · type · interface · enum · const enum · export default 식
           (let · 문장은 S328 — 틱을 넘는 상태는 컴포넌트에, ADR-0056 4). 최상위 const 는 기본 타입 상수식 (S415 — 11장)
           이나 defineComponent({ … }) (15장)
import     import { a, b as c } from "./상대경로" · from "sandbox" (SDK). 기본 · 이름공간 · 부수 효과 · import type ·
           동적 import 는 없다 (S321 · S322). 경로 = 가져오는 파일의 폴더 기준, 확장자 없이 ("./b" → b.ts), "." · ".." 마디,
           첫 폴더 (scripts/) 밖으로 나갈 수 없다. 없는 파일 · 없는 export · 순환 import 는 S416 (resolveImportPath)
           (v0.4 M4-T1, ADR-0075) 다른 팩: from "@<팩 id>/<scripts 안 경로>" → 그 팩의 scripts/<경로>.ts. 그 팩이 이 팩의 직접
           의존 (pack.json dependencies · requires) 이어야 한다 — 아니면 · 모양이 틀리면 · 없는 파일이면 S416. 정적 링크:
           가져온 함수는 이 팩의 모듈로 컴파일되고 (쓰는 파일만), 의존 팩의 컴포넌트 · 시스템 · export 는 그 팩의 것이다
           (등록 · 실행은 한 번). IDE 는 tsconfig.json paths "@<팩>/*" (sbx install · add 가 갱신 — 14장)
export     export 선언 · export default defineSystem({ … }) 하나 (17장 — 다른 식은 S423). export { } · export * · export = 는 없다 (S320)
```

## 2. 낱말 (렉서 — `script/lang/Lexer`)

```text
공백       스페이스 · 탭 · \v · \f · NBSP(U+00A0) · U+FEFF. 줄바꿈 \n · \r\n · \r · U+2028 · U+2029
주석       // 한 줄 · /* 여러 줄 */ — 줄바꿈이 든 /* */ 는 줄바꿈 하나로 친다 (ASI — JS 와 같다)
글자       코드 (이름 · 연산자) 는 ASCII 만. 문자열 · 템플릿 · 주석 안은 UTF-8 무엇이든. 이름의 한글 등은 S101
           [v0.3 뒤 검토]. UTF-8 이 아닌 바이트열은 S100 (렉서가 멈춘다)
이름       [A-Za-z_$][A-Za-z0-9_$]*. JS 엄격 모드 예약어 + TS 예약어 (let · static · interface · private …) 는 이름이 아니다.
           문맥 낱말 (type · as · from · of · readonly · async · get · set · declare · namespace) 은 이름이다
숫자       10진 (123 · 1.5 · .5 · 1. · 1e3 · 2.5E-1), 0x · 0b · 0o, 구분자 _ (숫자 사이에만). 값은 f64 로 정확하게 반올림
           (from_chars, 없는 표준 라이브러리는 C 로케일 strtod_l — 로케일 무관). "정수 리터럴" = 소수점 · 지수 없음 (i32 후보).
           오류 S106: 0 으로 시작하는 10진수 (017 — 0o17), 끝 · 겹 구분자, 숫자 뒤에 바로 글자, 2^53 을 넘는 진법 정수.
           BigInt (123n) 는 S310
문자열     '…' · "…". 이스케이프 \n \t \r \b \f \v \0 \xHH \uHHHH \u{H…} (≤ U+10FFFF), 서로게이트 짝 → 코드 포인트 하나,
           짝 없는 서로게이트 · 8진 이스케이프는 S105, 그 밖의 \x 는 x 자신, \ 줄바꿈 = 줄 이음. 닫히지 않으면 S103
템플릿     `…${식}…` — 끼운 식 안의 { } 는 깊이로 따라간다 (중첩 템플릿 됨). 템플릿 안의 \r\n 은 \n. 닫히지 않으면 S108
정규식     없다 — '/' 는 언제나 나눗셈 (식 자리의 / 는 S336)
```

## 3. 문법 (파서 — `script/lang/Parser`, AST — `script/lang/Ast`)

```text
Module      := Item*
Item        := Import | export? Decl | export default Expr ;
Decl        := function Name ( Params ) (: Type)? Block
             | const Name (: Type)? = Expr ;          | type Name = Type ;
             | interface Name { PropSig* }           | const? enum Name { Name (= Expr)?, … }
Params      := (Name : Type ,)*                       — 타입이 없는 매개변수는 검사기가 거절 (S414 — 시스템 메서드의 ctx · e 는 문맥 타입, 17 · 18장)
PropSig     := readonly? Name : Type  (; , 줄바꿈으로 나눈다)
Type        := Prim ([])* (| Prim ([])*)*             Prim := Name (< Type, … >)? | null | void | { PropSig* } | ( Type )
Stmt        := Block | ; | (const|let) Name (: Type)? (= Expr)? ; | Expr ; | if ( Expr ) Stmt (else Stmt)?
             | while ( Expr ) Stmt | do Stmt while ( Expr ) | for ( Init? ; Expr? ; Expr? ) Stmt
             | for ( (const|let) Name of Expr ) Stmt | switch ( Expr ) { (case Expr : | default :) Stmt* … }
             | break ; | continue ; | return Expr? ;
Expr        := 대입 (= += -= *= /= %= **= <<= >>= &= |= ^= &&= ||= ??=) > 삼항 ?: > ?? > || > && > | > ^ > & >
               === !== > < > <= >= (as const) > << >> > + - > * / % > ** (오른쪽 결합) > 단항 ! ~ + - ++ -- > 뒤붙이
               . [ ] ( ) ++ -- > 기본 (숫자 · 문자열 · 템플릿 · true · false · null · 이름 · ( 식 ) · [ … ] · { … })
Object      := { (Name : Expr | "키" : Expr | Name | Name ( Params ) (: Type)? Block) , … }   — 마지막은 메서드 (onTick(ctx) { })
```

```text
ASI        JS 규칙: 식은 줄을 넘어 이어지고 (f\n(1) 은 호출), 문장은 ; · } · 파일 끝 · 앞 줄바꿈에서 끝난다. return · break ·
           continue 다음 줄바꿈과 뒤붙이 ++ -- 앞 줄바꿈에서 끊긴다. 같은 줄의 else 앞에는 ; 가 필요하다 (JS 와 같이 S201).
           do-while 뒤의 ; 는 없어도 된다. 줄바꿈 뒤의 as 는 이어지지 않는다 (TS)
대입       대입 · ++ · -- 는 식 문장 (for 의 초기 · 갱신 포함) 의 맨 위에만 — 식 안 (if (a = 1) · f(i++) · a = b = c) 은 S334.
           대상은 이름 · 필드 · 원소만 (S203)
타입 인자  Array<Array<i32>> 의 >> 는 > 둘로 나눈다
?? 섞기    ?? 와 && · || 는 괄호 없이 섞지 않는다, 단항 뒤의 ** 는 괄호로 (S202 — JS 문법 오류와 같다)
AST        평평한 풀 + 자식 구간, 마디 종류마다 자식 자리가 정해져 있다 (Ast.hpp 의 표). dump() = S 식 한 줄 (시험의 기준)
```

## 4. 부분집합 밖 (S3xx — TS 는 받지만 GenesyraScript 에 없다)

| 코드 | 문법                                                      | 대신                                         |
|------|-----------------------------------------------------------|----------------------------------------------|
| S301 | class                                                     | interface + 최상위 function, 상태는 컴포넌트 |
| S302 | try · catch · finally · throw                             | 반환값, 실행 중 오류는 트랩 (ADR-0056 5)     |
| S303 | var                                                       | const · let                                  |
| S304 | 함수 식 · 함수 안의 함수 · 콜백 인자가 아닌 자리의 화살표 · 바깥 지역 이름을 잡는 화살표 (클로저) | 최상위 function · 내장의 콜백 인자 자리의 캡처 없는 화살표 (v0.5 M8-T3, 25.1) |
| S305 | async · await · 제너레이터 · for await                    | 시뮬레이션은 기다리지 않는다                 |
| S306 | for-in                                                    | 배열 · 질의를 for-of                         |
| S307 | 레이블 문장 · 레이블 break / continue                     | —                                            |
| S308 | with · debugger                                           | —                                            |
| S309 | typeof · void · delete · instanceof · in 연산자           | —                                            |
| S310 | BigInt 리터럴                                             | number · i32                                 |
| S311 | == · !=                                                   | === · !==                                    |
| S312 | >>> · >>>=                                                | >> (i32 — ADR-0056 3)                        |
| S313 | 펼침 · 나머지 (...)                                       | 배열을 넘긴다                                |
| S314 | 선택 연결 ?.                                              | if (x !== null) 로 좁힌다                    |
| S315 | new (내장 컬렉션 밖) · this · super                       | 객체 리터럴 · ctx 매개변수, new Map · Set (v0.5 M8-T4) |
| S316 | 데코레이터 @ · 비공개 이름 #x                             | —                                            |
| S317 | 구조 분해 (선언 · 매개변수)                               | 이름 하나씩                                  |
| S318 | 쉼표 연산자 · 여러 선언 (let a, b)                        | 문장을 나눈다                                |
| S319 | declare · namespace · module · abstract                   | 파일 하나 = 모듈 하나                        |
| S320 | export { } · export * · export =                          | export 선언                                  |
| S321 | 기본 · 이름공간 · 부수 효과 import, import type          | import { 이름 } from "…"                     |
| S322 | 동적 import()                                             | 정적 import                                  |
| S323 | getter · setter                                           | 필드 · 함수                                  |
| S324 | 널 아님 단언 x! · 확정 대입 let x!                        | if (x !== null)                              |
| S325 | 타입 단언 (as T · <T>e) · satisfies                       | as const 만                                  |
| S326 | 선택 매개변수 · 기본값 매개변수 · 선택 필드 x?: T         | 모든 인자, T \| null                          |
| S327 | 사용자 함수 · 타입의 타입 매개변수 (제네릭)              | —                                            |
| S328 | 모듈 최상위의 let · 문장                                  | 컴포넌트 · const                             |
| S331 | 타입 문법: 리터럴 · 튜플 · 함수 · 교차 · 색인 서명 · 메서드 서명 · keyof · typeof · A.B · extends | enum · interface |
| S332 | 계산된 키 · 숫자 키                                       | 이름 키 · 배열                               |
| S333 | 태그 템플릿                                               | —                                            |
| S334 | 식 안의 대입 · ++ · --                                    | 문장으로                                     |
| S335 | 선언 없는 for-of (for (x of xs))                          | for (const x of xs)                          |
| S336 | 정규식 리터럴                                             | —                                            |

검사기 (11장) 가 더하는 것: any · unknown · undefined · 타입 없는 매개변수 · 객체 키 순회 · Math.random · Date 등
이름 수준의 금지, 상수식이 아닌 최상위 const, switch 의 빈 case 가 아닌 fallthrough.

## 5. 타입 · 숫자 (v0.3 M1-T2 — `script/lang/Types`, ADR-0056 3 · 6)

```text
타입 이름   number · boolean · string · void (반환 타입만) · null · T[] · Array<T> · T | null · { x: T; … } · interface ·
            type 별칭 (순환 S417) · enum · SDK 의 i32 · Entity · ServerContext (import { … } from "sandbox").
            any · unknown · never · object · Record · ReadonlyArray … 은 S413. bool 은 없다 (boolean). Map<K, V> · Set<T>
            (v0.5 M8-T4 — 25.3) 의 키는 i32 · number · string · boolean · enum
유니언      T | null 과 T | undefined (v0.5 M8-T2 — ADR-0085 5) 만 (null | T · 괄호 · 겹친 null 도 같다). 서로 다른 타입의
            유니언은 S417, T | null | undefined 는 S331. T | undefined 는 Array.pop · shift (25장) 같은 "없음" 결과의 타입 —
            T | null 과 서로 넣을 수 없다 (tsc 와 같다, 표현은 같다). undefined 값은 비교 · 대입 · 반환에, x !== undefined 가 좁힌다
number      f64 (JS 와 같은 뜻)
i32         32 비트로 감싼다. i32 ∘ i32 (+ - * %) → i32, 비트 연산 (& | ^ << >> ~) 은 언제나 i32 (number 도 JS ToInt32),
            / · ** → number, 섞으면 number. number → i32 는 toI32(x) 만 — 단 정수 · i32 범위의 상수식 (리터럴 · const ·
            접은 식) 은 그대로 들어간다 (S409). idiv(a, b) = 정수 나눗셈. 상수의 i32 산술도 감싼다 (2147483647 + 1 → -2^31)
enum        정수 값 (자동 증가 · 상수식, S418), 이름 있는 타입 — i32 · number 로 넓어지고 거꾸로는 아니다, 다른 enum 과 비교 없음
넣기        같은 타입 · i32 → number · enum → i32 · number · null 과 T → T | null · undefined 와 T → T | undefined. 배열 원소 · 구조체 필드는 양쪽으로 맞아야
            한다 (참조라 — readonly 필드도, 실행 배치가 같아야 해서 — 12장). 구조체는 필드 이름 집합이 같아야 한다 (객체
            리터럴의 빠진 · 남는 필드 S404)
연산        조건 · && · || · ! 는 boolean 만 (S408 · S422 — x !== null · x !== 0 로 쓴다), === !== 는 맞는 타입끼리,
            < > <= >= 는 두 수 · 두 문자열, 문자열 + 기본 타입 → string, ?? 는 T | null 의 왼쪽에만 (S422)
f32         컴포넌트 필드 종류 — 읽으면 f64, 쓰면 f32 로 반올림 (15 · 16장)
string      불변 UTF-8, 비교는 바이트 순서. .length (i32)
T[]         참조, .length (i32) · .push(x) (i32) · 내장 메서드 (25.2 — v0.5 M8-T2). 빈 리터럴 [] 은 타입이 필요하다 (S414).
            첨자는 i32 · number
Math        min · max (모두 i32 면 i32) · abs · floor · ceil · round · trunc · sign · sqrt · sin · cos · tan · atan2 · pow · exp ·
            log · hypot → number, 상수 PI · E · LN2 · LN10 · LOG2E · LOG10E · SQRT2 · SQRT1_2. Math.random 은 S413
```

## 6. 메모리 · 실행 (v0.3 M2-T1 — 13장, ADR-0056 4 · 5, ADR-0057 5)

호출 하나 (콜백 한 번) 의 아레나, GC 없음, 스크립트 전역 가변 상태 없음. 트랩 = 그 호출을 멈춘다 — 그 호출이 쌓은 쓰기 ·
명령을 버리는 것은 Host 바인딩 (호출 단위 쓰기 버퍼 — 16장).

## 7. 결정론

```text
- 렉서 · 파서 · 검사기 · 코드 생성의 출력은 입력 소스만의 함수다: 로케일 · 시간 · 디렉터리 순서를 보지 않는다 (04 4.5) —
  모듈은 경로 정렬 순, 의존이 먼저 (위상 순서)
- 상수 접기는 실행과 같은 규칙 (f64 연산 · i32 감싸기 · fmod · pow). 숫자 → 문자열은 접지 않는다 (JS Number#toString 은 VM — 13장)
- 숫자 리터럴은 정확히 반올림한다 (툴체인이 달라도 같은 f64)
- GenesyraScript 타깃은 sbx_simulation_flags (04 4.6) 를 쓴다 — VM 의 부동소수 연산 (13장) 을 위해
```

## 8. 진단

```text
형식   "<파일>:<줄>:<열>: 오류 S201 — <설명>"   줄 · 열은 1 부터, 열은 코드 포인트 단위 (ContentIssue 와 같은 "오류/경고 규칙 — 설명")
번호   S100 소스 (UTF-8 · 크기)  S101 알 수 없는 글자  S103 문자열  S104 주석  S105 이스케이프  S106 숫자  S108 템플릿
       S201 기대한 낱말이 없다  S202 괄호가 필요한 섞기  S203 대입 대상  S204 중첩이 너무 깊다 (> 200 — kMaxParseDepth)
       S299 오류가 너무 많다 (> 64 — kMaxParseErrors, 거기서 멈춘다)  S3xx 부분집합 밖 (4장)  S4xx 이름 · 타입 (11장)
       S500 검사 오류가 있어 코드를 만들지 않는다  S501 상한 (레지스터 4096 · 상수 65535 · 명령) — 함수를 나눈다
       S502 생성한 코드가 검증을 통과하지 못했다 (컴파일러 버그 — 보고한다)
모음   첫 오류에서 멈추지 않는다 — 문장 단위로 회복해 나머지를 계속 본다. 믿지 않는 소스라 깊이 · 오류 수에 상한이 있다
고치는 법 ✅ v0.9 M6-T4 (ADR-0126) script/lang/DiagnosticHelp — 코드마다 (뜻, 고치는 법 한 줄), 컴파일러가 쓰는 모든 코드 (시험이 소스와
       맞춘다). Diagnostic.help · ContentIssue.help, describeWithHelp = 문장 + "\n    고치는 법: …" — sbx check · doctor · Studio 콘텐츠 창 ·
       빌드 보고 · 프로젝트 열기 오류. 문장은 그 자리의 사실, 고치는 법은 코드의 안내 (섞지 않는다)
골든   흔한 실수 18 가지 (TS 습관 · 타입) 의 문장 + 고치는 법 = tests/data/script_diagnostics.golden.txt (바꾸면 SBX_UPDATE_GOLDEN=1).
       export class · export var 는 S301 · S303 (S320 은 export 모양 — export { } · export *)
```

## 9. 구현 위치

```text
script/                GenesyraScript (정적 라이브러리) — 의존 Foundation 만 (ECS · 그래픽 · OS 를 모른다, ADR-0056 9)
  lang/Diagnostic      진단 · 목록                 lang/Token · Lexer   낱말 · 렉서
  lang/Ast             마디 풀 · dump              lang/Parser          파서 · ASI · 부분집합 검사 · 회복
  lang/Types           타입 표 · 넣기 규칙          lang/Checker         이름 · 타입 검사 · 좁히기 · 상수 접기 → Program
  api/HostApi          Host 함수 표 · 불투명 타입 · 정규형 · 지문 (10장)
  api/MathBuiltins     Math 함수 · 상수 표 (검사기 · 검증기 · VM 이 같이 — 자리가 MATHF 의 번호)
  api/ComponentSchema  스크립트 컴포넌트의 정규 스키마 · 이름 규칙 · 엔진 이름공간 · f32 반올림 (15장)
  api/SystemEvents     시스템 이벤트 종류 · GameEvent 필드 · 예산 상한 (18장)
  lang/Codegen         Program → bc::Module (compileScripts = 검사 + 생성 + 검증)
  vm/Bytecode          명령 · 타입 표 · 모듈 · serialize · deserialize · disassemble
  vm/Verifier          verify · sameType · loadModule (읽기 + 검증)
  vm/Numbers           JS 수 규칙 (ToInt32 · Number#toString · round · pow · min/max · UTF-16 길이) — 검사기 접기와 VM 공용
  vm/Interpreter       Interpreter (call · 아레나 · 예산 · 트랩) · Value · IHost · IScriptExecutor (실행 경계 — v0.9 M6-T4)
  vm/ScriptExecutor    makeScriptExecutor (종류 → 실행자) · describeCallDifference (실행자 계약 비교 — ADR-0127), vm/ExecutorKind
  sdk/SdkGenerator     sandbox.d.ts 생성 (Host 표 · 불투명 타입 · SDK 내장)
script/tools/          GenesyraScriptTools (정적 라이브러리 — GenesyraScript 위, APP-B-03 · ADR-0268): 제작 프로그램의 언어 도구.
                       게임 런타임 (Core · Network · Server · Client 런타임 · 게임 층) 은 링크 · include 하지 않는다
  tools/LanguageService  완성 · hover · 서명 · 이름 바꾸기 · 빠른 고침 (27 장)
  tools/LanguageIndex    작업 공간 색인 — 정의 · 참조 · 기호 (ADR-0207)   tools/ProgramCache  검사 결과 기억
  tools/MemberCatalog    내장 타입 멤버 표 (배열 · 문자열 · Map · Set · 컬렉션 · Math · vec2)
  tools/Formatter        서식 맞추기 — 배치를 지키는 포매터 (줄바꿈 · 낱말 · 주석 그대로, 낱말열이 같아야 적용 — ADR-0234)
core/script/          엔진 쪽 (GenesyraCore — GenesyraScript 를 링크한다)
  ScriptHost           Host 바인딩 목록 · 계약 검사 (도메인마다) · ScriptHost (IHost — 호출마다 ctx 핸들, 로그)
  ScriptValues         컴포넌트 값 바이트 → VM 칸 (서버 · 클라이언트 Host 공용)
  ClientScriptHost     클라이언트 바인딩 목록 · ClientScriptHost (복제 월드 읽기 · 글자 · 줄 — 21장)
  ClientScriptSystems  client 시스템을 프레임마다 (onUpdate · 프레임 연료 · 트랩이면 끔 — 21장)
  ScriptClock          진단 시계의 타입 (부르는 쪽이 넣는다 — 22장)
  ScriptComponents     스키마 → ecs 동적 컴포넌트 설명 → 카탈로그 (15장)
  ScriptSystemAdapter  단계 16b — 팩 바이트코드마다 인터프리터, (팩 순서, id) 차례로 onTick (17장) · 17d — onStart · onEvent ·
                       onStop (18장)
sdk/sandbox.d.ts      생성한 SDK 선언 (커밋 — 시험이 생성 결과와 같은지 본다)
경계                   cmake: sbx_forbid_link(GenesyraScript GenesyraCore …) · (Core · Network · Server · Client 런타임 · 게임 층
                       GenesyraScriptTools), tools/check_includes.py: script/ → foundation · script, 그래픽 · OS 헤더 금지,
                       script/tools 는 script/ 나머지 · core · network · 게임 런타임이 include 하지 않는다 (script-tools —
                       픽스처 tests/arch/fixtures/script · core/BadScriptTools)
시험                   tests/unit/script (unit_script) — 낱말 · 우선순위 · ASI · 선언 · 타입 · 부분집합 S3xx 전부 · 회복 · 상한 ·
                       잘린 소스와 의사 난수 바이트열 (죽지 않는다), 검사기 (test_checker — 규칙마다 받는 · 거절하는 예, 모듈
                       사이, Host 표 지문)
```

## 10. Host API 표 (v0.3 M1-T2 — `script/api/HostApi`, ADR-0057)

```text
단일 정의   constexpr 표 kHostFunctions: id (영속 이름) · 주인 타입 · 멤버 · 속성/메서드 · 결과 · 매개변수 (≤ 4) · 도메인 ·
            효과 (read · write · structural · random · log · display) · 연료 · 설명. 검사기는 이 표로 ctx.멤버 를 찾는다 (d.ts 를 읽지 않는다)
지문        hostApiFingerprint = 정규형 줄 ("ctx.log ServerContext.log(string): void server log 16") 을 정렬해 FNV-1a 64,
            kHostApiVersion 과 함께 — .sbc 머리 (12장). 시험이 값을 고정한다 (표를 바꾸면 같은 커밋에서)
지금 항목   ctx.tick: i32 (read) · ctx.log(string): void (log). 불투명 타입 Entity · ServerContext.
            (v0.3 M3-T3 — 16장) ctx.read(entity, ref): T | null · ctx.has(entity, ref): boolean (read) · ctx.query(ref): Entity[]
            (read, 16 + 개체마다 1) · ctx.write(entity, ref, value: T): void (write). 제네릭 ABI Component · ComponentData ·
            ComponentDataOrNull · EntityList — T 는 Component 인자가 정한다 (isComponentGeneric).
            (v0.3 M5-T3 — 21장) 주인 ClientContext · 도메인 Client: client.tick · frame · dt · read · has · query · label · print.
            지문 e02f109682ecb304 (더하기만이라 kHostApiVersion 1 그대로)
[계획]      난수 (ctx.random) · 생성 · 파괴 · 점수 · 컴포넌트 붙이기 · 떼기, 엔진 컴포넌트의 ComponentRef (권한 표와 함께) — v0.5 M2
            (20 3장, ADR-0080)
```

## 11. 이름 · 타입 검사 (v0.3 M1-T2 — `script/lang/Checker`)

```text
차례       1 파일마다 파싱 (경로 정렬)  2 import 그래프 (S416 — 없는 파일 · 순환은 그 import 를 끊는다)
           3 모듈마다 의존 순서로: import 묶기 → 최상위 이름 (값 · 타입 이름공간 — enum 은 둘 다, 같은 이름 S402) →
             interface 필드 (재귀 됨) → type 별칭 → 함수 서명 → enum · 최상위 const (소스 순서 — 앞 것만 쓴다, S403)
           4 함수 몸. 반환 타입이 없으면 처음 부를 때 몸을 먼저 검사해 추론 (return 타입이 다르면 S412, 재귀면 S421)
파싱 오류  그 모듈은 검사하지 않고, 그 모듈에서 가져온 이름은 Error 타입 — 이어지는 오류가 없다
범위       블록마다 (for · for-of · switch 도). 함수 몸 = 매개변수와 같은 범위. 같은 블록의 뒤 선언을 앞에서 쓰면 S403,
           안쪽 블록의 같은 이름 (가리기) 은 된다
좁히기     if (x !== null) · x === null 의 else · && · || · ! · ? : · 한쪽이 빠져나가는 if (if (x === null) return) 뒤.
           좁히는 것은 대입이 없는 이름 (const · 최상위 const · 몸에서 대입하지 않는 let · 매개변수) 뿐 — 보수적, 필드는 아니다.
           좁히지 않은 T | null 의 필드 · 메서드 · 첨자 · for-of 는 S407
흐름       return 이 모든 길에 있어야 한다 (void 아니면 S412 — if/else 양쪽 · default 있는 switch). switch 의 빈 case 가
           아닌 떨어짐은 S420. break · continue 자리 S419
최상위     const = number · i32 · boolean · string · enum 상수식 (리터럴 · 연산 · 앞의 const · enum 값 · NaN · Infinity ·
           Math 상수). 함수 호출 · 배열 · 구조체는 S415 (표 상수는 [v0.3 뒤 검토]). export default · 객체 메서드는 defineSystem 만 (17장 — 밖은 S423).
           예외 하나: const X = defineComponent({ … }) — 상수 인자를 스키마로 읽는다 (15장, S424 · S425)
금지 이름  Date · console · eval · JSON · Map · Promise · setTimeout · parseInt … 은 S413 (이유와 대안을 말한다 — undefined 는
           v0.5 M8-T2 부터 값 · 타입, 5장).
           SDK 이름을 가져오지 않으면 import { i32 } from "sandbox" 를 안내한다
결과       Program: 타입 표 · 심볼 · 함수 (서명 · 추론한 반환) · 모듈마다 마디 → (타입, 가리키는 것 — 심볼 · 필드 · Host 함수 ·
           내장 · enum 멤버 · length · push), 마디 → 상수값. IR (M1-T3) 이 이것을 읽는다
TS 와 다른 점 (더 엄격 — 받으면 tsc 도 받는다): 조건은 boolean 만, x === null 은 x 가 T | null 일 때만, 반환 타입을 추론한 함수도
           모든 길이 return, 배열 · 구조체 필드는 양쪽으로 맞아야 한다, let 에 초기값, 재귀 함수에 반환 타입
```

| 코드 | 뜻                                                                                     |
|------|----------------------------------------------------------------------------------------|
| S401 | 없는 이름 · 타입                                                                       |
| S402 | 같은 범위에 같은 이름 (변수 · 매개변수 · 필드 · enum 멤버 · 객체 키 · import)           |
| S403 | 선언하기 전에 쓴다                                                                     |
| S404 | 타입이 맞지 않다 (넣기 · 인자 · 반환 · 객체 리터럴 필드 · case · ? : · 배열 원소)       |
| S405 | 인자 수                                                                                |
| S406 | 그 타입에 없는 필드 · 메서드 · 멤버                                                    |
| S407 | null 일 수 있다 — 좁힌다                                                               |
| S408 | 조건은 boolean                                                                         |
| S409 | number → i32 (toI32), i32 범위 밖 · 정수 아닌 상수, i32 % 0                            |
| S410 | 대입할 수 없다 (const · 최상위 const · readonly · Host 속성)                           |
| S411 | 값이 아닌 것 (함수 · 타입 · enum · 내장을 값으로), 부를 수 없는 것                      |
| S412 | 반환 (void 가 값을 · 값이 없이 · 모든 길이 아님 · 추론 타입이 다름)                     |
| S413 | GenesyraScript 에 없는 전역 · 타입 이름                                                 |
| S414 | 타입을 적어야 한다 (매개변수 · 빈 배열 · null 초기값 · 초기값 없는 let)                 |
| S415 | 최상위 const 는 기본 타입 상수식                                                       |
| S416 | import (경로 · 없는 파일 · 없는 export · 순환 · 같은 경로 둘)                           |
| S417 | 지원하지 않는 타입 모양 (T \| null 이 아닌 유니언 · 별칭 순환 · void 자리 · 타입 인자) |
| S418 | enum 값 (i32 정수 상수만)                                                              |
| S419 | break · continue 자리                                                                  |
| S420 | switch 떨어짐                                                                          |
| S421 | 재귀 함수의 반환 타입                                                                  |
| S422 | 연산자 · 피연산자 타입 (조건 밖의 && · ! 포함)                                         |
| S423 | export default 의 defineSystem 아닌 식 · defineSystem 밖의 객체 메서드                  |
| S424 | defineComponent 의 정의 (모양 · id · version · 필드 · 기본값 · 범위 · 플래그 — 15장)      |
| S425 | defineComponent · field 를 최상위 const 의 정의 밖에서                                    |
| S426 | defineSystem 의 정의 (모양 · id · domain · intervalTicks · 콜백 서명 · events · eventsPerTick · 모르는 키 · 하나 더 — 17 · 18장) |
| S427 | defineSystem 을 export default 밖에서 (const · 식 · 함수 안)                              |

## 12. 바이트코드 (v0.3 M1-T3 — `script/vm/Bytecode` · `Verifier`, `script/lang/Codegen`, ADR-0058)

```text
모듈        팩 하나 = 모듈 하나 (모든 스크립트 파일을 잇는다). 함수 번호 = 검사기의 함수 순서, export = (파일 경로, 이름) → 함수,
            시스템 표 (v0.3 M4-T1 — id 오름차순: id · 파일 · onTick 함수 번호 · intervalTicks, 17장)
기계        레지스터 기계. 함수마다 레지스터 표 (≤ 4096, 레지스터마다 타입) + 명령열 (8 바이트 고정 {op, 0, a, b, c}).
            매개변수 = r0 … rn-1, 호출 인자 = 연속 레지스터 c … c+n-1, 점프 대상 · 32 비트 즉시값 = b | c << 16
값          8 바이트 칸 하나 — i32 · f64 비트 · bool · 참조 · 불투명 핸들. 프레임 시작에 모두 0 (null · false · 0)
타입 표     Void · I32 · F64 · Bool · String · Opaque(abi) · Array(원소) · Box(안쪽) · Struct(필드 — 이름 순).
            검사기 타입 → 표: enum = I32, T | null = (T 가 참조면) T · (기본 · 불투명이면) Box(T), 구조체는 필드 이름 (바이트)
            순 배치 — 같은 필드 집합 + 같은 필드 타입 = 같은 배치 (그래서 5장의 구조체 필드는 양쪽으로 맞는다)
명령        이동 · 상수 (MOV LOADI LOADB LOADF LOADS LOADNULL), i32 (ADDI … SHRI · MINI MAXI · IDIV · NEGI NOTI — 감싼다,
            REMI · IDIV 는 0 이면 트랩), f64 (ADDF … POWF · NEGF · MATHF), 변환 (I2F · F2I = JS ToInt32 · F2IDX = 정수가
            아니면 트랩), 비교 (EQ · LT · LE × I F S, EQB · EQR 참조 · EQO 불투명 · NOTB — > · >= 는 자리를 바꾼다), 문자열
            (CONCAT · TOSTRI · TOSTRF · TOSTRB = JS Number#toString · STRLEN = UTF-16 단위), 배열 (NEWARR ARRLEN ARRGET ARRSET
            ARRPUSH — 늘리기는 push 만, 범위 밖은 트랩), 구조체 · 상자 (NEWOBJ GETF SETF BOX UNBOX), 흐름 (JMP JMPT JMPF CALL
            CALLH RET RETV TRAP), 컴포넌트 (LOADK a ← components[b] — v0.3 M3-T3, 값 = stableId), 내장 (INTR a ←
            kIntrinsics[c](b …) — v0.5 M8-T2, script/vm/Intrinsics, 25장), 함수 참조 (LOADFN a ← functions[b] — M8-T3,
            타입 Func(매개변수 → 결과), 값 = 번호 + 1). 원소 · 필드 · 상자 명령은
            타입마다 나누지 않는다 (검증기가 타입을 안다). ComponentRef<T> = Opaque(Component) — T 는 검사기만 안다 (ADR-0060 4)
코드 생성   지역 변수 · 매개변수는 레지스터 하나씩, 식의 임시는 문장이 끝나면 타입별로 돌려 쓴다. 넣는 자리의 변환 (i32 → f64 ·
            T → T | null 상자 · null 리터럴 = 그 자리 타입의 LOADNULL · 좁힌 이름의 UNBOX · Nullable(A) → Nullable(B))
            을 명령으로. 계산 순서는 소스 순서 (JS — a() > b() 도 a 먼저, 대입은 대상 → 값), 상수는 접힌 값을 그대로.
            가변 Math (min · max · hypot) 는 둘씩 잇는다 (hypot(a, b, c) = hypot(hypot(a, b), c), hypot(x) = abs(x)).
            함수 끝: void 면 RET, 아니면 TRAP 1 (검사기가 막는다). 만든 모듈은 바로 검증한다 (못 지나면 S502)
줄 표       ✅ v0.9 M6-T4 (형식 11 — ADR-0124) 함수마다 (pc, 줄, 열) 칸 — 그 pc 부터 다음 칸 앞까지의 명령이 온 소스 자리 (줄 · 열 =
            Diagnostic 의 SourcePos — 열은 코드 포인트, 27 5장). 코드 생성이 문장 · 식 마디마다 자리를 바꾸고 (호출은 부른 이름의
            첫 글자), 자리가 바뀔 때만 칸을 더한다. 함수 머리 = 매개변수 · 마지막 RET. bc::findLine (이진 탐색) · describeSite —
            트랩은 "scripts/a.ts:12:5 (clamp)" (줄 표가 없으면 "scripts/a.ts:clamp pc 3"). 실행 · 검증에는 쓰지 않는다
            (자리만). 함수마다 선언 자리 (줄, 열 — 0 = 모름, 프로파일의 함수 자리 — ADR-0125). 크기: 시험 프로그램 명령 256 개에 칸 193 개, 모듈 5,019 → 7,335 바이트 (측정 — 메모리에만, 2026-11-11)
지역 이름   ✅ v0.9 ST-06-7 (형식 12 — ADR-0132) 함수마다 {레지스터, 이름, pc [begin, end)} — 매개변수 · const · let · for-of 변수
            (지역은 레지스터를 다시 쓰지 않는다), 선언 뒤부터 둘러싼 블록 · 문장 끝까지. 디버거만 읽는다 (실행 · 검증은 보지 않는다).
            BRK (디버그 중단점) 명령은 디버그 세션의 모듈 사본에만 — 검증기가 거절한다
검증기      함수마다 한 번 훑기 (흐름 분석 없음): 번호 (레지스터 · 상수 · 함수 · import · 필드 · 점프) 가 범위 안, 명령마다 피연산자
            타입, 호출 인자 · 결과 = 서명, 마지막 명령은 RET · RETV · JMP · TRAP, pad = 0, 타입 표 (원소 · 상자 안쪽 · 필드
            이름 순 · void 아님), INTR 의 서명 틀 (배열 · 원소 · 원소 | undefined · 같은 타입 · 기본 타입 · 콜백 서명 — 없는 내장
            번호 거절), Func 는 레지스터에만 (배열 원소 · 필드 · 상자 · 함수 매개변수 · 결과 거절 — 그래서 바깥에서 함수 번호를
            넣을 길이 없다), LOADFN 의 함수 서명 = 레지스터 타입,
            문자열 UTF-8, 컴포넌트 표 (이름 규칙 · 겹침 · 엔진 이름공간 아님 — v0.3 M6-T2), import = Host 표의
            id · 서명, export 겹침, 머리 (형식 · Host 버전 · 지문 —
            다르면 VersionMismatch: 소스에서 다시 컴파일). 실행 중 확인 (null · 범위 · 0 · 연료 · 스택) 은 VM 의 트랩 (13장)
파일 .sbc   "SBXC" · 형식 6 (M3-T3 형식 2 = 컴포넌트 표 · LOADK, M4-T1 3 = 시스템 표, M4-T2 4 = 콜백 · 구독, M5-T3 5 = 시스템의
            도메인 · onUpdate, v0.5 M8-T2 6 = INTR, M8-T3 7 = 함수 참조 Func · LOADFN, M8-T4 8 = Map · Set 타입, M8-T5
            9 = 컬렉션 Coll, v0.6 NG-04 10 = 시스템의 onMigrate, v0.9 M6-T4 11 = 함수마다 줄 표 —
            옛 형식은 VersionMismatch) ·
            hostApiVersion · 지문, 타입 · 문자열 · 수 · import · 컴포넌트 (id — 이름 규칙 · 겹침 없음) · 함수 (명령 뒤 줄 표: 개수 ·
            (pc, 줄, 열) u32 — 개수 ≤ 명령 수, pc 오름차순 · 명령 안, 줄 · 열 ≥ 1, 아니면 ParseError · 선언 줄 · 열 u32) · export · 시스템 표 (리틀 엔디안, 개수마다
            상한과 남은 크기 검사 — 거대한 개수에 할당하지 않는다). 남는 바이트 · 잘림은 ParseError. 체크섬 없음 (ADR-0058 8).
            .sbc 는 디스크에 두지 않는다 — 콘텐츠 로드가 소스에서 컴파일한다 (패키지는 소스를 싣는다). 세이브의 스크립트 시스템
            상태 (트랩 수 · 꺼짐) 는 모듈 바이트의 digest 로 묶여 있어 형식이 바뀐 뒤의 첫 로드에서는 되살리지 않는다 (0 부터)
결정성      같은 소스 = 같은 바이트 (상수 표 · 타입 표의 순서는 처음 쓴 순서, 계산 순서를 C++ 인자 순서에 맡기지 않는다)
```

## 13. 인터프리터 (v0.3 M2-T1 — `script/vm/Interpreter` · `Numbers`)

```text
입력        검증한 Module 만 (Debug 에서 다시 검증). 부르기 = call(함수 · 또는 (파일, export)) + 인자 (기본 · 불투명 값 — 참조는
            넘길 수 없다). 결과 CallResult {trap, value, function, pc, message, fuelUsed, stack (트랩 호출 경로 — v0.9 M6-T4)}. (v0.3 M4-T2) call(함수, 인자, 칸) — 구조체
            매개변수는 칸 목록으로 이 호출의 아레나에 만든다 (Host 결과와 같은 잎 규칙, 칸 수가 다르면 BadCall — onEvent 의 GameEvent)
아레나      호출마다 새로: call 처음에 앞 호출의 객체 (문자열 · 배열 · 구조체 · 상자) 를 통째로 버린다 (GC 없음). 결과의 문자열 ·
            배열은 다음 call 전까지 stringOf · arrayAt · fieldOf 로 읽는다. 상수 문자열은 모듈의 표를 그대로 가리킨다 (복사 없음)
참조 칸     0 = null, 1 … = 아레나 객체 (자리 + 1), 최상위 비트 = 상수 문자열. 불투명 칸은 Host 가 준 핸들 그대로 (VM 은 해석하지 않는다)
프레임      레지스터 칸을 한 줄로 (프레임마다 그 함수의 레지스터 수, 0 으로). 호출 = 인자 칸을 새 프레임의 r0 … 로 복사
예산        연료 (기본 1,000,000 — 명령마다 1, 문자열 잇기는 + 바이트/32, Host 함수는 + 표의 fuelBase), 호출 깊이 128, 레지스터 칸
            합 2^18, 아레나 4 MiB (객체 머리 32 + 칸 8 + 문자열 바이트 — 어림), 배열 길이 2^20, 문자열 1 MiB, Host 호출 65,536 번
            (v0.3 M4-T3 — 넘으면 HostError). 시스템 호출의 연료는 틱 예산이 줄인다 (19장)
트랩        Unreachable (TRAP) · NullReference · IndexOutOfRange (늘리기는 push 만) · NotAnIndex (xs[1.5]) · DivideByZero (i32 % 0 ·
            idiv(a, 0)) · OutOfFuel · StackOverflow · OutOfMemory · HostError (Host 실패 · Host 없음) · BadCall (바깥 호출의 번호 ·
            인자 수). 트랩은 그 호출만 멈춘다 — 같은 인터프리터로 다음 호출을 할 수 있다. 예외를 쓰지 않는다
수 규칙     i32 감싸기 (u32 로 계산), -2^31 / -1 = -2^31 · -2^31 % -1 = 0, 시프트는 & 31. f64 는 한 번에 한 연산
            (sbx_simulation_flags). REMF = fmod, POWF · Math.pow = jsPow (pow(1, NaN) · (-1) ** ±∞ = NaN), Math.round = 반은 +∞ 쪽 ·
            -0 지킴, min · max 는 NaN 우선 · -0 < +0, sign 은 ±0 · NaN 그대로. F2I = ToInt32, F2IDX 는 정수 · i32 범위만
문자열      TOSTRF = JS Number#toString (가장 짧은 왕복 자릿수 — to_chars, 지수는 1e+21 · 1e-7 부터), TOSTRI 10 진, STRLEN = UTF-16
            단위, 비교는 UTF-8 바이트 순
Host        CALLH → IHost::call(표의 항목, 인자) — 문자열 인자는 내용 (string_view) 으로, 첫 인자는 주인 (ctx). 실패하면 HostError.
            (v0.3 M3-T3) 구조체 T 는 칸 목록으로: 인자 ComponentData 는 펼치고 (HostArg::fields), 결과 ComponentDataOrNull ·
            EntityList 는 HostResult::values 로 만든다 — 레지스터 타입을 따라, 잎은 i32 · f64 · bool · 불투명 · 상자 (불투명) ·
            중첩 구조체 (깊이 4) 만, 칸 수가 다르거나 다른 모양이면 HostError (16장). HostResult::extraFuel 만큼 연료를 더 쓴다.
            (v0.7 M4-T1 (2)) 결과 String 은 HostResult::text 를 이 호출의 아레나에 문자열로 (넘으면 OutOfMemory)
결정성      같은 모듈 · 같은 인자 · 같은 Host 응답 = 같은 결과 · 같은 연료 (시험이 본다)
호출 경로   ✅ v0.9 M6-T4 (ADR-0126) 트랩이면 CallResult.stack = (함수, pc) 안쪽부터 바깥까지 16 칸 (더 깊으면 안쪽 15 + 맨 바깥) — 바깥
            프레임의 pc 는 부른 CALL · INTR (내장 콜백). 시스템 트랩 로그 · lastTrap 은 "scripts/a.ts:6:10 (helper) ← :14:20 (onTick)"
            (describeTrapSite — 같은 파일은 줄인다). 성공 호출에는 모으지 않는다
```

## 14. Host 바인딩 · SDK (v0.3 M2-T2 — `core/script/ScriptHost`, `script/sdk/SdkGenerator`, ADR-0057 2 · 4)

```text
바인딩      hostBindings() = 엔진 구현의 명시 목록 (id · 서명 — 주인 ctx 가 첫째 · 구현 함수). checkHostBindings 가 계약을 본다:
            표의 Server 도메인 항목마다 구현이 정확히 하나, 서명 = 표, 표에 없는 · 다른 도메인 항목의 구현 없음, 함수 포인터 있음.
            단위 시험 + ScriptHost 생성 (Debug). Client 도메인은 clientHostBindings · checkClientHostBindings (21장, ADR-0067)
ScriptHost  VM 의 IHost. beginCall(tick, 스크립트 이름) 이 ctx 핸들을 새로 낸다 (표지 0x5C78… + 호출 번호) → 그 값을 ctx 인자로
            넘기고, 끝나면 endCall. Host 함수는 첫 인자가 지금 열린 호출의 ctx 인지 본다 — 지난 호출의 ctx · 위조한 핸들 · 열린
            호출 없음 = HostError (ADR-0057 4)
지금 항목   ctx.tick = 열린 호출의 틱. ctx.log = 서버 로그 "script" 범주 "<스크립트> t<틱>: <글>" + recentLogs (256 줄 — 틱마다 256
            줄까지, 넘은 줄은 버리고 droppedLogs 로 센다 — v0.3 M4-T3), 한 줄
            1024 바이트 (넘으면 UTF-8 글자 경계에서 자르고 …). 로그는 세계 상태가 아니라 바로 나간다 (트랩이어도 남는다)
컴포넌트    (v0.3 M3-T3) beginCall(tick, 이름, 월드) · endCall(commit) — 컴포넌트 항목 · 개체 핸들 · 쓰기 버퍼는 16장.
            엔진의 시스템 단계 (16b) 에서 부르기는 17장 (v0.3 M4-T1)
SDK         sbx sdk [<폴더>] 가 sandbox.d.ts 를 쓴다 (기본 지금 폴더). declare module "sandbox" { i32 · toI32 · idiv · 불투명
            interface (__sandboxOpaque 표지 — 리터럴로 만들 수 없게) + 주인 타입의 멤버 (속성 = readonly, 메서드 = 표의 매개변수
            이름) }. 머리에 Host API 버전 · 지문. 저장소의 sdk/sandbox.d.ts 가 생성 결과와 같아야 한다 (시험) — Host 표를 바꾸면
            같은 커밋에서 sbx sdk sdk. 컴포넌트 정의 선언 (Vec2 · Field · field · defineComponent · ComponentRef) 은 M3-T1 — 15장
프로젝트    (v0.3 M5-T1, ADR-0065) sbx new 가 <프로젝트>/sdk/sandbox.d.ts · tsconfig.json (generateTsconfig — strict · noEmit,
            include = sdk/sandbox.d.ts · content/*/scripts/**/*.ts) 을 만든다. sbx check 가 낡은 · 없는 d.ts · JSON 아닌 tsconfig 를 P6
            경고로, 스크립트 요약 · 시스템 목록을 보인다. 패키지에는 넣지 않는다
            (v0.4 M4-T1, ADR-0075) 팩 사이 import 용 paths: sbx install · update · add · remove 가 스크립트가 있는 팩 (content/ ·
            .sandbox/packages) 마다 "@<팩>/*" → "<팩 폴더>/scripts/*" (baseUrl ".") 와 include ".sandbox/packages/*/scripts/**/*.ts"
            를 넣는다 (project::refreshTsconfig). 만든 그대로의 파일만 고친다 — compilerOptions · include 를 사용자가 고쳤으면 둔다.
            팩이 없으면 v0.3 의 바이트 그대로. sandbox.d.ts 는 그대로 (다른 팩의 타입은 그 팩의 소스가 준다)
```

## 15. 스크립트 컴포넌트 (v0.3 M3-T1 — `script/api/ComponentSchema`, 검사기, `core/script/ScriptComponents`, ADR-0059)

```ts
import { defineComponent, field } from "sandbox";
export const enum ManaState { Idle, Regen, Empty }
export const Mana = defineComponent({
  id: "rpg.mana",                                   // 이름공간.이름 — 엔진 이름공간 (core · ai · life · game · net · persist ·
  version: 1,                                       //   debug · render · editor · client · server · script · sandbox · sbx) 금지
  fields: {
    current: field.f32(100, { min: 0, max: 1000 }), // 기본값?, { min, max }? — i32 · f32 · f64
    maximum: field.f32(100),
    resting: field.bool(false),                     // bool (기본값?)
    anchor: field.vec2(0, 0),                       // vec2 (x?, y?) — f32 둘
    caster: field.entity(),                         // 개체 참조 — saveId 로 저장, 기본 null
    state: field.enumOf(ManaState.Idle),            // enum — 인자 = 기본 멤버이자 필드 타입
  },
  // persistent · replicated · editorVisible (기본 true), serverOnly (기본 false — 켜면 replicated 기본 false)
});
```

```text
읽기       검사기가 실행하지 않고 읽는다: 최상위 const 의 초기값이 defineComponent(객체 리터럴 하나) 일 때만. 모든 값은 상수식
           (리터럴 · 앞의 const · enum 멤버 · 연산). 결과 = Program::components (스키마 · 심볼 · 값 구조체 타입) — 오류가 있는
           정의는 넣지 않는다 (그 const 는 Error 타입 — 이어지는 오류 없음)
스키마     api::ComponentSchema: id · version (1 ~ 65535, 기본 1) · 플래그 · 필드 (≤ 64, 이름 = 식별자, **이름 순으로 정렬** —
           선언 순서를 바꿔도 같은 컴포넌트) · 정의 자리. 기본값은 범위 안 · 유한, i32 기본값과 범위는 정수, f32 · vec2 는 f32 범위
           안이고 f32 로 한 번 반올림 (roundToF32 — 엔진도 같다). 한 프로그램 안에서 id 하나
값 타입    i32 → i32, f32 · f64 → number, bool → boolean, vec2 → Vec2 { x, y: number }, entity → Entity | null, enumOf → 그 enum.
           값 구조체 (ComponentDecl::dataType) 는 ctx.read 의 결과 타입이다 (16장). 컴포넌트 const 의 타입 = ComponentRef<이름>
           (지역 const 에 담고 넘길 수 있다, 같은 컴포넌트끼리 === — 최상위 const 에는 담을 수 없다 S415)
금지       함수 안 · 식 안의 defineComponent · field (S425), const 에 타입 적기 · 모르는 키 · 축약 { id } (S424)
엔진       core/script registerScriptComponents(카탈로그, 스키마들): 엔진 이름공간 · 이미 있는 이름 (내장 · 앞 팩) 은 거절하고
           (ScriptComponentProblem — "파일:줄: 컴포넌트 'id' — 이유"), 나머지는 ecs 동적 컴포넌트로 넣는다 (02 9.6 — 형식은 같은
           필드를 이름 순으로 가진 C++ 컴포넌트와 바이트 단위로 같다). Persistent → Hashed (내장과 같다)
콘텐츠     (M3-T2) 콘텐츠 팩의 scripts/ 를 로드 0 단계에서 팩마다 컴파일 → 콘텐츠의 카탈로그 (11-CONTENT-SCHEMA 11장). 진단은
           콘텐츠 문제 (sbx check · 서버 · 클라이언트). Prefab · Rule · 명령 · Inspector · 세이브 · WorldHash · 복제가 스크립트
           컴포넌트를 내장처럼 다룬다
d.ts       sandbox.d.ts 의 defineComponent<F> 가 ComponentRef<{ 필드: 값 타입 }> 를 돌려준다 (tsc 쪽 타입). enumOf<E> 는 제약 없는
           타입 매개변수라 tsc 가 enum 리터럴을 enum 타입으로 넓힌다
세이브     (M3-T4, ADR-0061) version 을 올리면 세이브를 자동으로 옮긴다 — 뺀 필드는 버리고 (경고), 더한 필드는 기본값, i32 가 된
           필드의 정수인 실수는 정수로, 그 밖의 종류 · 범위 불일치는 로드 실패. 같은 version 에서 필드를 빼면 실패, 더하기만이면
           기본값 + 경고 (09 6장). 더 새 version 의 세이브 = VersionMismatch
```

## 16. 컴포넌트 읽기 · 질의 · 쓰기 (v0.3 M3-T3 — Host 표 · `script/vm/Interpreter` · `core/script/ScriptHost`, ADR-0060)

```ts
import { ServerContext, i32 } from "sandbox";
import { Mana } from "./mana";
export function regen(ctx: ServerContext): i32 {
  let n: i32 = 0;
  for (const e of ctx.query(Mana)) {          // Entity[] — saveId 오름차순
    const m = ctx.read(e, Mana);              // Mana | null — 값 복사
    if (m !== null) {
      m.current = Math.min(m.current + m.regen, m.max);
      ctx.write(e, Mana, m);                  // 값 통째 — 호출이 끝나면 적용
      n = n + 1;
    }
  }
  return n;
}
```

```text
타입       read(e, ref) → T | null · has(e, ref) → boolean · query(ref) → Entity[] · write(e, ref, T). ref 는 ComponentRef<T>
           (아니면 S404), T 는 구조로 맞춘다 (같은 필드의 interface 도 된다). 인자 수 S405
값         읽기 = 복사 (고쳐도 월드가 바뀌지 않는다 — write 로). f32 는 f64 로 넓혀 읽고, 쓸 때 한 번 반올림. vec2 = Vec2 구조체,
           entity 필드 = Entity | null (저장은 saveId — 없는 · 죽은 개체면 null)
쓰기 검사  범위 (min · max — f32 는 반올림한 값으로) · 유한 (NaN · ±Infinity 는 HostError — 세이브 JSON 에 없다) · f32 범위 · 개체
           필드는 이 호출의 핸들 (→ saveId) 이나 null. 개체에 그 컴포넌트가 없으면 HostError (붙이기 · 떼기는 [계획] — 10장).
           enum 필드의 값이 멤버인지는 보지 않는다 (i32 — 내장 enum 과 같다)
버퍼       (개체, 컴포넌트) 마다 마지막 값 하나 (처음 쓴 차례, 호출당 65,536). 같은 호출의 read 는 버퍼를 먼저 본다. endCall(true)
           가 차례대로 풀에 쓰고, 트랩 (endCall(false)) 이면 통째로 버린다 — 반쯤 적용된 상태가 없다
질의       saveId 오름차순 (풀 순서와 무관 — 세이브 → 로드 뒤 같다), 65,536 개를 넘으면 HostError, 연료 16 + 개체마다 1.
           여러 컴포넌트를 한 번에 묻는 질의는 [검토 M6]
핸들       호출마다 새 표 — 표지 0x5E00 · 호출 번호 아래 16 비트 · 자리. 같은 개체 = 같은 핸들 (=== 가 된다), 지난 호출 · 위조 ·
           죽은 개체 = HostError. ScriptHost::entityHandle 이 바깥 (시스템 단계 — M4) 의 개체를 인자로 넘긴다
컴포넌트   LOADK 의 값 = stableId. Host 는 월드 카탈로그에서 찾고 스크립트 컴포넌트와 엔진 접근 표의 컴포넌트만 받는다 (모르는
           컴포넌트 · 표에 없는 엔진 컴포넌트 = HostError — 16.1). 월드 없이 연 호출 (beginCall 에 월드 없음) 의 컴포넌트 항목도
           HostError
VM 경계    T 는 칸 목록 (필드 이름 순, Vec2 는 그 자리에서 x · y, 상자는 null = 0). 칸 수 · 잎 모양이 레지스터 타입과 다르면 HostError
           — 위조한 바이트코드가 Host 값을 참조로 읽지 못한다 (13장)
결정성     같은 월드 · 같은 호출 = 같은 결과 · 같은 WorldHash (시험), 쓰기 뒤 세이브 → 로드 해시 일치
```

### 16.1 엔진 컴포넌트 읽기 · 쓰기 (v0.5 M2-T1 · T2 — `script/api/EngineComponents` · `core/script/EngineComponentAccess`, ADR-0080 1)

```ts
import { ServerContext, ClientContext, Entity, Transform, Health } from "sandbox";
export function hp(ctx: ServerContext, e: Entity): number {
  const h = ctx.read(e, Health);     // Health | null — { max, value: number }
  const t = ctx.read(e, Transform);  // Transform | null — { position: Vec2, rotation: number }
  return h === null ? 0 : h.value;
}
```

```text
표         script/api/EngineComponents — 항목 (id · 스크립트 이름 · 읽기 도메인 · 필드 이름 순 · 종류) 하나가 검사기 · d.ts ·
           Host 바인딩 · Host API 지문의 근거. v0.5 M2-T1 표: Collider (core.collider — radius, 서버만) · Energy (life.energy —
           drainPerSecond · max · value) · GameSession (game.session — result · rule · state · stateTick · team, i32) · Health
           (life.health — max · value) · Movement (core.movement — accel · arriveRadius · goal · hasGoal · maxSpeed, 서버만) ·
           Owner (game.owner — player, M2-T5) ·
           Transform (core.transform — position · rotation) · Velocity (core.velocity — value). 서버만 = 복제하지 않는 컴포넌트
검사기     import 하면 값 = ComponentRef<이름> (LOADK 의 id = 표의 id), 타입 = 데이터 구조체 (읽기 전용으로 쓰지 않아도 — 값 복사).
           ctx.write 에 쓰기 None 항목 (Collider · GameSession — 엔진 관리) 을 넘기면 S404, 클라이언트 함수 (client.read …) 에
           서버만 항목이면 S404, 표에
           없는 이름 (Identity …) 은 S416. 심볼 · 타입 인덱스에 kEngineComponentFlag — P.components (카탈로그에 넣는 스크립트
           정의) 와 섞지 않는다
값         카탈로그의 writeJson (reflect) 에서 표의 필드만 같은 칸 규칙으로 (I32 — u8 · u32 · Tick 은 i32 범위만, F32 → f64, Bool,
           Vec2 → x · y). 쓰기 버퍼의 값이 있으면 그것 (read-your-writes)
쓰기       (M2-T2) 쓰기 Server 항목 — Transform · Velocity · Movement · Health · Energy. ctx.write 의 값을 칸 → JSON patch →
           카탈로그 patchJson (FieldMeta 범위 · 타입 — 엔진 명령과 같은 검사, 복사본에 적용해 전부 맞을 때만) → 쓰기 버퍼
           (스크립트 컴포넌트와 같다 — 호출 끝에 쓴 차례로, 트랩이면 버림). 유한 · f32 범위가 아니면 HostError. ClampToWorld
           필드 (Transform.position · Movement.goal) 는 WorldGrid::clampPoint 로 자른다 (오류 아님). 권한 (쓰기 None) 이 먼저 —
           개체에 그 컴포넌트가 없어도 "엔진 관리". 공간 색인은 다음 틱 단계 4 가 다시 만든다, 체력 · 에너지 0 이하는
           LifecycleSystem 의 죽음 규칙. 버퍼는 바이트 복사 — 쓸 수 있는 내장 컴포넌트는 trivially copyable (static_assert ·
           표 검사가 지킨다)
검증기     LOADK 의 컴포넌트 표에 엔진 이름공간 id 는 접근 표에 있을 때만 (위조 모듈 — 표에 없는 엔진 컴포넌트는 거절)
지문       항목 · 필드 · 읽기 · 쓰기 · 필드 규칙이 Host API 지문에 든다 (더하기만이면 kHostApiVersion 1 그대로 — M2-T2 뒤
           0x873db25651702f35)
[계획]     game.score (배열) · core.tags (비트 — 이름으로 has · add · remove) · core.prefab (문자열) · 개체 참조 필드 — 칸 종류가
           따로 필요하다. 붙이기 · 떼기 · spawn · destroy (M2-T3)
```

### 16.2 구조 변경 (v0.5 M2-T3 — Host 표 · `core/script/ScriptHost` · `core/simulation/ScriptStructural`, ADR-0080 2 · 3)

```ts
import { ServerContext, Entity, defineComponent, field } from "sandbox";
export const Mark = defineComponent({ id: "t.mark", fields: { n: field.i32() } });
export function make(ctx: ServerContext): void {
  const e = ctx.spawn("t.rock", 1.5, 2.5);   // Entity | null — 이 틱 끝에 생긴다
  if (e !== null) { ctx.add(e, Mark, { n: 7 }); }
}
```

```text
함수       ctx.spawn(prefab, x, y): Entity | null · ctx.destroy(e) · ctx.add(e, Comp, value: T) · ctx.remove(e, Comp) — 서버만
           (효과 Structural). spawn 의 결과 ABI = EntityOrNull (새 값 — .sbc 의 ABI 값은 끝에 더한다, 레지스터는 상자)
버퍼       호출마다 모은다 (부른 차례). 트랩 없이 끝나면 월드 큐로, 트랩이면 버린다. 월드는 16b (17 의 Native ECB · Prefab
           생성 다음) 와 17d 끝에 넣은 차례로 적용 — 새 개체의 saveId · netId 가 그 차례 (결정적)
새 개체    같은 호출에서 spawn 한 개체는 핸들만 (표지 0x5E01): read → null, has → false, write → HostError, add · destroy ·
           remove 는 그 개체를 가리킨다 (적용 때 만든 개체로). 다음 호출부터는 보통 개체
add        스크립트 컴포넌트만 — 기본값 칸 위에 T 를 쓴다 (write 와 같은 검사 — 범위 · 유한 · 핸들은 HostError). 엔진 컴포넌트
           붙이기 · 떼기는 S404 [계획] (접근 표에 붙이기 권한이 없다)
상한       호출마다 spawn 64 · destroy 256 · add/remove 256, 월드 틱마다 spawn 1,024 (넣은 것 + 이 호출의 것)
버림       상한 · 없는 Prefab · 경계 밖 · NaN 위치 (spawn → null) · 지난 · 위조 · 죽은 핸들 (destroy · add · remove) · 엔진
           컴포넌트 (실행 때) · 적용 때 대상이 없거나 이미 붙어 있음 — 트랩 없이 세기만 (SimulationWorld::scriptStructuralStats
           — spawned · destroyed · added · removed · dropped, 세이브 · 해시 밖)
```

### 16.3 시간 · 난수 · 반경 질의 (v0.5 M2-T4 — Host 표 · `core/script/ScriptHost`, ADR-0080 4 · 5)

```text
ctx.time          초 = tick / 30 (속성)
ctx.random()      0 이상 1 미만 (53 비트 f64). ctx.randomInt(lo, hi) — lo 이상 hi 이하 (lo > hi HostError, i32 전체 가능)
흐름              RandomService.stream(Purpose::Script, fnv1a64(시스템 id)) — 시스템 id = beginCall 의 이름 (ScriptSystemAdapter 가
                  넘긴다). 틱마다 새로 열고, 같은 시스템이 그 틱에 여러 번 불리면 (onTick · onEvent) 이어 쓴다. 같은 월드 · 틱 · 시스템
                  = 같은 수열, 다른 시스템을 더하거나 빼도 그대로. 세이브할 상태가 없다 (틱 안에서만)
ctx.near(x, y, r) · ctx.nearWith(x, y, r, Comp)   반경 안의 개체 — 단계 4 의 공간 색인 (틱 처음의 위치 — 이 틱에 옮기거나 만든
                  것은 다음 틱부터), saveId 오름차순 (query 와 같다), nearWith 는 그 컴포넌트를 가진 것만 (스크립트 · 접근 표의 엔진
                  컴포넌트). 반경 0 ~ 128 · 유한 (아니면 HostError), 1,024 개를 넘으면 HostError, 연료 16 + 개체마다 1
도메인            모두 서버만 (클라이언트에는 client.dt · frame 이 있다)
```


### 16.4 플레이어 표 (v0.5 M2-T5 (4a) — ADR-0093)

```text
ctx.playerCount(): i32          접속한 플레이어 수 (서버 명령 PlayerJoin · PlayerLeave 로 바뀌는 시뮬레이션의 표 — 리플레이에 기록, 재생 때 같은 값)
ctx.playerId(index: i32): i32   id 순 index 번째 플레이어의 번호 (범위 밖 -1). 번호 = 명령의 issuer = game.owner.player
ctx.playerRole(id: i32): i32    0 observer · 1 player · 2 editor · 3 admin · 4 owner, 없으면 -1
도메인 · 비용                    서버만 · 연료 1 · 읽기 (Host 표 effect Read). 이름 · 팀 · 클라이언트 쪽은 [계획] (Host 결과에 문자열이 없다)
결정성                          표는 세이브 · WorldHash 밖 — 서버가 월드를 열면 첫 틱 명령 단계에서 지금 접속으로 다시 채운다 (스크립트 16b 보다 먼저)
```

```text
ctx.setOwner(e: Entity, player: i32): void   (v0.5 M2-T5 (4b) — ADR-0094) 주인 플레이어 — game.owner 가 없으면 붙이고 있으면 바꾼다. 서버만 ·
                                             Structural · 연료 4, 16.2 의 구조 변경 버퍼 (호출 끝 적용 · 같은 호출의 새 개체 핸들 · 붙이기 · 떼기와
                                             같은 상한). 0 = 주인 없음, 0 ~ 65535 밖이면 HostError (그 호출의 쓰기를 버린다)
```

타이머 (v0.10 RT-06-10 조각 1 — [ADR-0138](adr/0138-script-timers-entity-key-onevent.md), `core/components/game/ScriptTimer.hpp`):

```text
ctx.after(ticks: i32, key: string): void     ticks 틱 뒤 한 번 — 만기 틱 (만든 틱 + ticks) 의 17d 에 이 시스템의 onEvent 로
                                             (e.kind === GameEventKind.Timer, e.key === key — 18장). 만기에 타이머는 없어진다
ctx.every(ticks: i32, key: string): void     ticks 틱마다 — 첫 만기는 ticks 틱 뒤, cancelTimer 까지 되풀이
ctx.cancelTimer(key: string): void           이 시스템의 그 키 타이머를 모두 지운다 (없으면 아무 일도 없다). 같은 호출에서 만든 것도
도메인 · 비용                                 서버만 · Structural · 연료 8 — 16.2 의 구조 변경 버퍼 (호출 끝 적용, 트랩이면 버린다)
범위                                         ticks 1 ~ 16 777 216 (2^24), key 1 ~ 47 바이트 — 밖이면 HostError. 호출마다 타이머 연산 64,
                                             시스템마다 살아 있는 타이머 1024 (넘으면 버리고 센다 — scriptStructuralStats)
데이터                                       타이머마다 개체 하나 — 엔진 컴포넌트 script.timer { system, key, dueTick, period } (세이브 ·
                                             WorldHash · 리플레이, 서버만 — 복제하지 않는다). 명령 · Prefab · ctx.add 로는 붙일 수 없다
같은 키                                      여러 번 만들면 여럿이다 — 바꾸려면 cancelTimer 뒤 after. 값은 싣지 못한다 (키 하나 — 값은 컴포넌트에)
```

월드 상태 (v0.10 RT-06-10 조각 2 — [ADR-0139](adr/0139-script-world-state-define-state.md), `core/components/game/ScriptState.hpp`):

```ts
import { defineSystem, defineState, field } from "sandbox";
export const Round = defineState({ id: "rpg.round", fields: { number: field.i32(1), kills: field.i32(0) } });
export default defineSystem({
  id: "rpg.round.count",
  events: { death: {} },
  onEvent(ctx, e) {
    const r = ctx.state(Round); // 값의 복사 — 늘 있다 (처음은 필드 기본값)
    r.kills += 1;
    ctx.setState(Round, r); // 호출이 끝나면 적용 — 같은 틱의 다음 onEvent 가 이 값을 읽는다
  },
});
```

```text
defineState({ … })                           defineComponent 와 같은 모양 · 같은 규칙 (15장 — id · version · fields · persistent …, S424 · S425).
                                             개체에 붙이지 않는다 — 월드에 하나. 타입은 ComponentRef<T>
ctx.state(s: ComponentRef<T>): T             값의 복사 (null 이 아니다). 이 호출에서 setState 한 값이 보인다. 서버만 · Read · 연료 8
ctx.setState(s: ComponentRef<T>, value: T): void   ctx.write 와 같은 쓰기 버퍼 — 범위 · 유한 검사 (밖이면 HostError), 호출 끝 적용, 트랩이면
                                             버린다. 서버만 · Write · 연료 16
섞지 않는다                                   상태를 ctx.read · write · has · query · add · remove 에, 컴포넌트를 ctx.state · setState 에 넘기면 S404
데이터                                       상태 개체 — 엔진 컴포넌트 script.state 를 가진 개체 하나. defineState 가 있는 콘텐츠면 엔진이 단계 16b
                                             앞에서 만들고 상태 컴포넌트를 기본값으로 붙인다 (세이브에서 왔으면 그대로, 새 상태만 더).
                                             세이브 · WorldHash · 리플레이 · Inspector 는 스크립트 컴포넌트 그대로. 클라이언트에서 읽기는 [계획]
```
## 17. 스크립트 시스템 (v0.3 M4-T1 — 검사기 · 시스템 표 · `core/script/ScriptSystemAdapter`, ADR-0062)

```ts
import { defineSystem } from "sandbox";
import { regen } from "./regen";               // 공용 코드는 최상위 function (16장의 예)
export default defineSystem({
  id: "rpg.mana.regen",                         // 이름공간.이름 (컴포넌트 id 와 같은 규칙) — 팩들 사이에 하나
  domain: "server",                             // 선택 — 기본 "server" ("client" 는 21장)
  intervalTicks: 3,                             // 선택 — 1 ~ 65535, 기본 1
  onTick(ctx) {                                 // ctx 는 적지 않아도 ServerContext, 반환은 void
    regen(ctx);
  },
});
```

```text
정의       모듈 (파일) 하나에 export default defineSystem({ … }) 하나. 값은 상수식 (검사기가 실행하지 않고 읽는다 — 15장과 같다).
           onTick 은 메서드로만 (onTick: f 는 S426) — 메서드 하나 = 함수 하나 (Program::functions, 이름 onTick), 매개변수는 ctx 하나나
           없음, 타입을 적으면 ServerContext, 반환 타입을 적으면 void. onStart · onStop · onEvent · events 는 18장 (onTick 도 선택 —
           콜백이 하나는 있어야 한다), stage 키는 없다. 결과 Program::systems (id · 파일 · 줄 · intervalTicks · 콜백 · 구독) — 오류
           있는 정의는 없다
진단       S426 정의 (모양 · id 규칙 · 엔진 이름공간 · 겹친 id · domain · intervalTicks · onTick 서명 · 모르는 키 · export default 둘),
           S427 자리 (const · 식 · 함수 안의 defineSystem), S423 export default 의 다른 식 · 밖의 메서드
바이트코드 모듈의 시스템 표 (.sbc 형식 3 ~ 5 — 12장): id 오름차순. 검증기가 id 규칙 · 순서 · 겹침 · 함수 번호 · onTick 서명
           ((ServerContext?) → void) · 주기 범위를 본다
콘텐츠     로드 0 단계가 팩마다 만든 모듈을 ContentDatabase::scriptPrograms 에 둔다 (11-CONTENT-SCHEMA 11장). 팩 사이의 같은 시스템
           id 는 V1
단계       시뮬레이션 단계 16b (03 2장) — Native System (5 ~ 16) 뒤, 17 Structural② 앞. System 이 도는 틱에만 (편집 단계 없음).
           순서 = (팩 로드 순서, 시스템 id 바이트 순), 틱 번호 % intervalTicks == 0 인 틱에. 시스템이 없는 콘텐츠는 단계가 없다
호출       시스템마다 ScriptHost::beginCall(틱, 시스템 id, 월드) → onTick(ctx) → endCall(트랩 아님). 쓰기는 호출이 끝나면 바로 적용 —
           뒤 시스템 · 17b · 17c 가 같은 틱에 본다. ctx.log 는 "<시스템 id> t<틱>: …"
트랩       그 호출의 쓰기만 버리고 다음 시스템으로 (그 시스템은 다음 주기에 다시 돈다). 로그는 시스템마다 처음 한 줄
           ("<id> t<틱>: 트랩 <종류> — <글> (<팩>/<함수> pc n)"), 그 뒤는 세기만 (ScriptSystemAdapter::trapCount · lastStats). 트랩이
           3 번 이어지면 시스템을 끈다 · 틱 연료 예산은 19장
d.ts       sandbox.d.ts 의 SystemDefinition = ServerSystemDefinition | ClientSystemDefinition · defineSystem 오버로드 둘 (tsc 쪽 타입 —
           onTick(ctx: ServerContext): void, domain: "client" 면 onStart · onUpdate · onLateUpdate · onStop(ctx: ClientContext) — v0.10 RT-06-7)
결정성     시스템 상태가 없다 (주기는 틱 번호로만) — 세이브 → 로드 · 늦은 합류 뒤에도 같은 틱에 같은 시스템이 돈다. 같은 콘텐츠 =
           같은 해시 (시험 · sbx_sim_check D1 · D2 · D5)
```

### 17.1 onPrePhysics — 단계 8b (v0.11 RT-06-2 — `core/script/ScriptSystemAdapter::runPrePhysics`, [ADR-0148](adr/0148-server-onprephysics-stage-8b.md))

```ts
export default defineSystem({
  id: "ball.steer",
  onPrePhysics(ctx) {                           // 단계 8b — Path 요청 뒤 · Movement 앞 (같은 틱의 onTick 은 적분 뒤)
    for (const e of ctx.query(Transform)) { const t = ctx.read(e, Transform) /* 틱 처음 위치 */ }
  },
})
```

```text
언제       System 이 도는 틱마다, Native Stage 8 (PathfindingRequest) 뒤 · 9 (Movement) 앞 — SystemScheduler 의 훅. onPrePhysics 가
           있는 시스템이 없으면 단계가 없다 (골든 그대로). 차례 = (팩 순서, 시스템 id)
허락       EcsRead · PhysicsCommand · Random · Time · Log — ctx.write · setState · spawn · destroy · add · remove · after · setOwner 는
           검사기 S404 (콜백 몸의 ctx 호출) · 실행 HostError (호출 토큰 — 도우미 함수 · 고친 바이트코드). 물리 명령은 17.2
예산       틱 연료 · 통계는 8b 가 새로 세고 16b · 17d 가 이어 쓴다 (한 틱의 합 kTickFuel — 19장)
형식       .sbc 형식 15 (시스템 표 onPrePhysics — 서버 시스템만), ABI 는 ServerContext (콜백마다 TS 타입 없음), Host 지문 그대로
```

### 17.2 물리 명령 (v0.11 RT-06-3 — `core/simulation/PhysicsCommand` · `SimulationWorld::applyPhysicsCommands`, [ADR-0149](adr/0149-physics-commands-prephysics-only-same-tick.md))

```ts
onPrePhysics(ctx) {
  for (const e of ctx.query(Velocity)) {
    ctx.applyForce(e, 0, -9.8)       // 속도 += 힘 × 1/30 (질량 1)
    ctx.applyImpulse(e, 2, 0)        // 속도 += 충격
    ctx.setVelocity(e, 3, 0)         // 속도 = 값
    ctx.teleport(e, 5, 5)            // 위치 = 값 (월드 경계로 자른다)
  }
}
```

```text
언제       onPrePhysics 에서만 (PhysicsCommand 권한 — onTick 은 S404 · HostError, 대신 ctx.write). 호출이 끝나면 (트랩 아님) 월드로,
           8b 의 모든 호출 뒤 · Native Movement (9) 앞에 (saveId, 넣은 차례) 로 적용 — 같은 틱의 적분 · 충돌이 본다
뜻         질량 1. core.movement 의 목표가 있는 개체는 그 뒤 Movement 가 다시 조향한다
거절       HostError (그 호출의 명령 · 쓰기를 다 버린다): 없는 개체 · 이 틱에 만든 개체, 유한하지 않거나 ±1e6 밖, core.velocity
           (힘 · 충격 · 속도) · core.transform (순간 이동) 없음, 틱 상한 1,024 (월드의 모든 onPrePhysics 합)
상태       틱 안에서 다 비운다 — 세이브 · 월드 해시 · 리플레이에 새 칸이 없다. 명령이 없으면 결과가 같다 (골든 그대로)
지문       Host API 1, 지문 0x7e7024b2d198fb7c (네 함수 — 옛 .sbc 는 다시 컴파일)
```

## 18. 시스템 콜백 · 이벤트 (v0.3 M4-T2 — 검사기 · `script/api/SystemEvents` · `core/simulation/SimulationScripts`, ADR-0063 · action 은 v0.5 M2-T5 (2))

```ts
import { defineSystem, GameEventKind } from "sandbox";
import { Mana } from "./mana";
export default defineSystem({
  id: "rpg.mana.events",
  eventsPerTick: 64,                                   // 선택 — 한 틱에 받는 onEvent (1 ~ 4096, 기본 256)
  events: {                                            // 구독 — 종류마다 하나, 값은 상수
    death: { tags: { all: ["prey"] } },                // tags = { all?, any?, none? } — 콘텐츠 태그 이름
    spawn: {},
    areaEnter: { min: [-4, -4], max: [4, 4], tags: { none: ["plant"] } },
    score: {},
    action: {},                                        // 받아들여진 PlayerAction (v0.5 M2-T5 (2))
    signal: {},                                        // 받아들여진 PlayerSignal (v0.5 M2-T5 (3) — 팩 signals.json)
  },
  onStart(ctx) { ctx.log("game start"); },             // 게임이 Running 이 된 틱 (세션이 없으면 틱 1)
  onEvent(ctx, e) {                                    // e: GameEvent
    const who = e.entity;                              // spawn · areaEnter 만 (death · score 는 null)
    if (e.kind === GameEventKind.Spawn && who !== null) {
      const m = ctx.read(who, Mana);
      if (m !== null) { m.current = m.max; ctx.write(who, Mana, m); }
    }
  },
  onStop(ctx) { ctx.log("game over"); },               // 게임이 Finished 가 된 틱 (세션이 없으면 없다)
  onMigrate(ctx) { /* 옛 세이브 고치기 */ },             // v0.6 NG-04 — 단계 밖, 세이브 마이그레이션 단계가 부를 때만
});
```

```text
단계       17d — 17c Triggers 다음 (그 틱의 명령 · System · ECB · Prefab 생성 · 게임 규칙 · 트리거가 끝난 뒤), System 이 도는
           틱에만. ① onStart (시스템 순서) ② onEvent (시스템 순서 → 구독 종류 death · spawn · areaEnter · score · action · signal → 일어난 차례)
           ③ onStop (시스템 순서). 콜백이 없는 콘텐츠는 단계가 없다 (03 2장)
시작 · 끝  onStart = 세션이 있으면 그 틱에 Running 이 됐다 (stateTick == 틱), 없으면 틱 1. onStop = 세션이 그 틱에 Finished 가
           됐다 (끝 조건 · game.end · abort). 저장된 값으로 알아내 세이브 → 로드한 월드가 onStart 를 다시 부르지 않는다. 일시정지
           중 abort · 스크립트를 나중에 더한 월드는 부르지 않는다
이벤트     그 틱 안에서만 (다음 틱으로 넘기지 않는다 — 스크립트 상태가 생기지 않는다). 앞 상태 = 트리거와 같은 단계 0 스냅숏
             death      Died (발생 순) — entity null, x · y 틱 처음의 위치 (그 틱에 생겨 죽었으면 0 · 태그 없음), value = 까닭
             spawn      EntitySpawned 중 17d 에 살아 있는 것 (생성 순) — entity · x · y 지금
             areaEnter  틱 처음에 사각형 밖 (또는 없었다), 지금 안 — saveId 순 (트리거 area_enter 와 같은 규칙)
             score      점수 칸마다 틱 처음 ≠ 지금 — team = 칸 (0 공용 · 팀 + 1), value = 지금, previous = 틱 처음 (세션이 있을 때)
             action     그 틱 명령 단계에서 받아들여진 PlayerAction (명령 적용 차례 = executeTick · issuer · sequence) — action = id,
                        player = 명령을 낸 쪽 (issuer, 0 = 서버), x · y = 고른 점, targets = 고른 대상 ((거리², saveId) 차례) 중
                        17d 에 살아 있는 것 (효과가 지운 대상은 빠진다), entity null. 콘텐츠 효과가 먼저 — 스크립트는 그 뒤의 규칙
                        (오목 판정). 거절된 명령 · 일시정지 편집 단계 (17d 가 없다) 의 행동은 오지 않는다. 구독이 없으면 모으지 않는다
             signal     그 틱에 받아들여진 PlayerSignal (명령 적용 차례 — 11 6.1장) — signal = id, player = 보낸 쪽, value = 값.
                        월드는 바뀌지 않는다 (규칙은 스크립트가). 거절된 신호 (선언 · 범위 · perTick · 세션) 는 오지 않는다
           tags 거르기는 death 는 틱 처음의 태그, spawn · areaEnter 는 지금 태그 (Rule · 트리거의 TagExpr 와 같다)
GameEvent  { action: string, entity: Entity | null, key: string, kind: GameEventKind, player · previous: i32, signal: string, targets:
           Entity[], team · value: i32, x · y: number } (읽기 전용, 칸 = 이름 순 — 해당 없는 action · key · signal 은 "", targets 는 []).
           GameEventKind { Death = 1, Spawn, AreaEnter, Score, Action, Signal, Timer, CollisionEnter, CollisionExit, TriggerEnter,
           TriggerExit } 는 SDK enum.
겹침       (v0.11 RT-06-5, ADR-0151) collisionEnter · collisionExit · triggerEnter · triggerExit — 단계 16a 의 겹침 쌍 변화 (Collision 이
           밀기 전 위치 · layer · mask 를 지난 겹침, 한쪽이라도 core.trigger 면 trigger 종류). 쌍 (작은 saveId, 큰) 차례, 쌍마다 두
           방향: e.entity = 자기 (17d 에 살아 있을 때만 — 아니면 null), e.targets = [상대] (살아 있을 때만), e.x · y = 자기 위치,
           tags 는 자기 쪽. 밀려도 겹친 채면 다시 내지 않는다 (Enter 한 번 · 떨어질 때 Exit). 지운 개체는 다음 틱 Exit — 둘 다 같은 틱에
           지워지면 없다. 상태 core.contacts (양쪽 개체 — 세이브 · 해시) 는 구독이 있을 때만, 개체마다 16 쌍 · 틱 4,096 쌍 (넘으면
           세고 버린다). client 시스템도 구독한다 (복제 — 프로토콜 20)
타이머     (v0.10 RT-06-10, ADR-0138) ctx.after · every 의 만기 — kind = Timer, key = 그 키. 구독하지 않는다: 만든 시스템의 onEvent 로만
           오고 events: { timer } 는 S426. 그래서 onEvent 만 있고 events 가 없는 시스템이 된다 (타이머만 받는다). 차례는 그 시스템의
           구독 이벤트 다음, (만기 틱, 만든 차례). onEvent 가 없으면 만기에 버리고 센다. onEvent 의 매개변수는 (ctx?, e?) — 적으면
           ServerContext · GameEvent. 종류 · 필드는 Host API 지문에 든다 (v0.5 M2-T5 (2) — 배치가 바뀐 옛 .sbc 는 지문으로 거절 →
           소스에서 다시 컴파일). 엔진은 문자열 칸을 글 목록의 자리로, 개체 목록 칸을 개수 + 원소로 넘긴다 (Interpreter::call)
구독       events 의 키 = death · spawn · areaEnter (min · max: [x, y] 필수, f32 로 반올림) · score · action · signal (키 없음) ·
           collisionEnter · collisionExit · triggerEnter · triggerExit (tags — v0.11). tags 의 이름은
           콘텐츠 로드가 태그 비트로 푼다 (없는 태그 V7). events 와 onEvent 는 함께 (S426). 바이트코드는 이름을 싣는다 (.sbc 형식 4)
예산       시스템마다 eventsPerTick (기본 256), 틱 전체 4096 — 넘은 이벤트는 건너뛰고 센다 (ScriptSystemAdapter::lastStats().cut).
           연료는 호출마다 (VM 기본). 이어짐 없음 — 콜백은 컴포넌트 값만 써서 새 이벤트를 내지 않는다 (생성 · 파괴 Host 항목이
           생기면 그 이벤트를 같은 틱 17d 목록 끝에 [계획])
트랩       그 호출의 쓰기만 버리고 다음 호출로 (17장과 같다 — 로그는 시스템마다 처음 한 줄, 콜백 이름을 붙인다)
d.ts       GameEventKind (const enum) · GameEvent · TagFilter · SystemEvents, SystemDefinition 의 onTick? · onStart? · onStop? ·
           onEvent? · onMigrate? · events? · eventsPerTick?
onMigrate  (v0.6 NG-04, ADR-0098 2) 세이브 마이그레이션 — 틱 · 단계 17d 에서는 부르지 않는다. SimulationWorld::runScriptMigration(id) 가
           지금 틱으로 한 번 (ServerContext — 읽기 · 쓰기 · 구조 변경, 틱 연료 하나, 트랩 정책 그대로 — 트랩 · 연료면 쓰기를 버리고 오류),
           구조 변경까지 적용하고 틱은 진행하지 않는다. onMigrate 만 있는 시스템도 된다 (S426 의 "콜백 없음" 에 들지 않는다), client 시스템은
           안 된다. 바이트코드 시스템 표에 onMigrate (.sbc 형식 10). 어느 세이브에 언제 부르나 (게임 버전 · 단계 표) 는 [계획 NG-04 (2)]
결정성     시뮬레이션 상태가 없다 — 같은 콘텐츠 = 같은 해시, 세이브 → 로드 뒤 이어 돌려도 같은 끝 해시 (시험)
```

## 19. 예산 · 트랩 정책 · 통계 (v0.3 M4-T3 — `core/script/ScriptSystemAdapter`, ADR-0064)

```text
호출 예산  연료 1,000,000 (kCallFuel) · 아레나 4 MiB · 깊이 128 · 칸 2^18 · 배열 2^20 · 문자열 1 MiB · Host 호출 65,536 (13장),
           질의 하나 65,536 개체 · 쓰기 65,536 (16장). 넘으면 트랩 — 그 호출의 쓰기를 버린다
틱 예산    16b + 17d 의 모든 스크립트 호출이 연료 4,000,000 (kTickFuel) 을 나눠 쓴다. 호출마다 min(1,000,000, 남은 연료) 로 돌고,
           남은 연료로 멈춘 호출은 "예산" (쓰기 버림 · 트랩 정책 밖), 남은 연료가 0 이면 그 틱의 남은 호출은 "건너뜀".
           onEvent 는 시스템마다 eventsPerTick · 틱 4,096 (18장). ctx.log 는 틱 256 줄 (넘으면 버리고 센다). 연료는 결정적이라
           끊기는 자리도 결정적이다 (벽시계를 보지 않는다 — 04)
트랩 정책  한 시스템의 호출 (콜백 무엇이든) 이 트랩으로 3 번 이어지면 (kDisableAfterTraps) 그 시스템을 끈다 — 그 틱의 남은 호출부터
           부르지 않는다. 트랩 없이 끝난 호출이 이어짐을 0 으로, 예산 · 건너뜀은 세지 않는다. 끌 때 경고 한 줄 (마지막 트랩)
상태       이어진 트랩 · 꺼짐은 시뮬레이션 상태 — 세이브 world.json "scriptSystems" (09 2장): 로드가 같은 id · 팩 바이트코드
           digest 면 되살리고, 스크립트를 고쳤으면 (digest 다름) 버리고 다시 켠다 (경고). 손으로 켜고 끄는 명령은 [계획]
통계       시스템마다 누적 (진단 — 세이브 · 해시에 없음): 호출 · 트랩 · 예산 · 건너뜀 · 연료 합 · 호출 하나의 최대 연료 · 마지막
           트랩 글 · 꺼짐 (ScriptSystemAdapter::counters · disabled). 틱 통계 lastStats (호출 · 트랩 · 예산 · 건너뜀 · 연료 · 버린
           로그). GenesyraServer · sbx_sim_check 가 끝날 때 시스템마다 한 줄:
             스크립트 rpg.mana.regen: 호출 10 · 트랩 0 · 예산 0 · 건너뜀 0 · 연료 합 12345 · 최대 2000 (꺼졌으면 " · 꺼짐")
           시간 (진단 시계) · 패널 표시는 22장 (v0.3 M5-T4)
```

## 20. 스크립트 오버레이 · 에디터 (v0.3 M5-T2 — `core/content/ContentOverlay` · `ContentLoader` · `editor/ui/ContentPanel`, ADR-0066)

```text
항목       오버레이 종류 Script (4) — 팩의 scripts/ 파일 하나. id = "<팩>.<경로 마디를 '.' 로, .ts 없이>" ("eco.ai.wander" =
           eco 팩 scripts/ai/wander.ts), 값 {"id", "source"} (16 KiB). 팩에 없는 경로면 새 파일, null = 팩 파일로
다시 만들기 오버레이 DB 를 만들 때 Script 항목이 있으면 그 소스를 팩에 넣어 팩을 다시 컴파일 — 진단은 팩 파일 자리, 하나라도 오류면
           그 편집을 거절. 컴포넌트 정의 (지문 · id 목록) 가 팩과 다르면 V11. 카탈로그는 팩 DB 의 것
월드       EditContent (명령 단계 2) 로 바이트코드가 바뀌면 어댑터를 다시 만든다 — 그 틱의 16b 부터. 이어진 트랩 · 꺼짐은 바뀌지 않은
           팩의 시스템만 옮긴다. 세이브 overlay/scripts/<id>.json, 복제 ContentOverlay (프로토콜 13), 리플레이 {"op": "content",
           "kind": "script"} — 클라이언트도 같은 로더로 같은 바이트코드
에디터     "콘텐츠" 창 종류 "스크립트": 소스 편집 · 검사 (오류마다 "  12 | <그 줄>") · 적용 · 팩 값으로 · 새 파일 (시스템 틀) ·
           이 파일의 시스템 요약 (10-EDITOR 8장)
```

## 21. 클라이언트 스크립트 (v0.3 M5-T3 — `core/script/ClientScriptHost` · `ClientScriptSystems`, `apps/client`, ADR-0067)

```ts
import { defineSystem } from "sandbox";
import { Mana } from "./mana";
export default defineSystem({
  id: "rpg.hud.mana",
  domain: "client",                             // 리터럴로 — ctx 의 타입을 정한다 (키 순서와 무관)
  onUpdate(ctx) {                               // ctx 는 적지 않아도 ClientContext. 클라이언트 프레임마다
    for (const e of ctx.query(Mana)) {          // 복제 월드 — netId 오름차순
      const m = ctx.read(e, Mana);
      if (m !== null) ctx.label(e, `마나 ${Math.floor(m.current)}`);
    }
    ctx.print(`틱 ${ctx.tick}`);
  },
});
```

```text
정의       client 시스템의 콜백은 onUpdate · onLateUpdate · onStart · onStop ((ClientContext?) → void — 하나 이상, 수명주기는 21.2 —
           v0.10 RT-06-7), onEvent + events (21.3 — 조각 2), onAction (21.4 — v0.10 RT-06-8). intervalTicks · onTick (예약 v0.7) · onMigrate 는 S426 (서버의 것), events 의
           areaEnter · timer 도 S426, server 시스템의 onUpdate · onLateUpdate 도 S426, domain 은 문자열 리터럴 (상수 이름은 S426).
           id 는 도메인과 무관하게 팩들 사이에 하나 (V1). .sbc 형식 5 의 시스템 표에 도메인 · onUpdate (12장), 형식 13 에 onLateUpdate —
           검증기가 같은 규칙
ctx        ClientContext — 서버 항목을 부를 수 없다 (ctx.write · ctx.log 없음 — 주인 타입이 다르다):
             tick (복제 월드의 서버 틱) · frame (1 부터) · dt (앞 프레임 뒤 실제 초 — 표시용)
             read · has · query — 복제 월드의 스크립트 컴포넌트 (복제되지 않는 것은 null · 빈 질의), 질의 = netId 오름차순 (개체마다
             연료 1), 개체 참조 필드는 null [계획]. 월드가 없으면 (세션 끝의 onStop) 질의는 빈 목록 (v0.10 RT-06-7 — 전에는 HostError)
             label(entity, text) — 이번 프레임 개체 위 글자 · print(text) — "스크립트" 칸 한 줄. 줄마다 256 바이트 (UTF-8 글자 경계
             에서 자르고 …), 프레임마다 글자 1024 · 줄 64 (넘으면 버리고 센다 — droppedDisplay)
서버       client 시스템을 돌리지 않는다 (ScriptSystemAdapter 가 건너뛴다). server 시스템이 없으면 어댑터도 단계도 없다 — client 시스템만
           있는 콘텐츠의 해시 · 세이브는 스크립트 없는 콘텐츠와 같다
클라이언트 NetworkSession 이 콘텐츠 (오버레이 포함 — 20장) 에 client 시스템이 있을 때 ClientScriptSystems 를 두고, update 마다
           스냅숏을 적용한 뒤 (팩 순서, id) 차례로 onUpdate (첫 스냅숏 전에는 돌지 않는다 — 21.2). 바이트코드가 바뀌면 (오버레이) 새로. 예산: 호출 연료 1,000,000 · 프레임
           연료 2,000,000 (kFrameFuel — 넘으면 "예산" · "건너뜀"), 트랩이면 그 호출의 표시를 버리고 3 번 이어지면 그 시스템을 끈다 —
           이 접속의 메모리에만 (세이브 · 서버와 무관, 콘텐츠가 바뀌면 다시 켠다). 첫 트랩 · 끔 · 첫 예산은 로그 한 줄
화면       Application 이 글자를 개체의 그린 자리 (보간 위치 — 스프라이트가 없으면 복제 위치) 위에 (ImGui 배경 목록 — 패널 아래),
           줄을 "스크립트" 칸에 그린다 — 패널을 숨겨도 (게임 화면). 칸은 줄이 있을 때만. 시스템 통계는 "스크립트 프로파일"
           패널 (22장 — M5-T4 에 옮겼다)
헤드리스   GenesyraClient 가 끝날 때 시스템마다 "클라이언트 스크립트 <id>: 호출 · 트랩 · 예산 · 건너뜀 · 연료 합 · 최대 (· 꺼짐)",
           마지막 프레임의 글자 · 줄 수와 줄
결정론     클라이언트 스크립트는 시뮬레이션 밖이다 — 표시는 그 화면에만 남고 서버로 아무것도 가지 않는다 (04 의 규칙이 닿지 않는다).
           frame · dt 는 클라이언트마다 다르다
[계획]     클라이언트 스크립트의 명령 보내기 (ctx.send) · 입력 · 소리 이벤트 · 엔진 컴포넌트 읽기 · 게임 UI (ctx.ui) — v0.5 M2-T6 · M3
           (20 2.5 · 3.8). 도형 · 스프라이트 그리기 · 개체 참조 풀기는 v0.6
```

### 21.1 입력 · 신호 · 소리 (v0.5 M2-T6 — `core/script/ClientScriptHost`, `apps/client`, ADR-0095)

```text
ctx.keyDown(name) · keyPressed(name) · keyReleased(name): boolean   팩 presentation/input.json 의 "play.<name>" 게임 키 — 이번 프레임
                                                                    (keyPressed 는 한 번, 같은 프레임의 누르기를 잃지 않는다). 없는 이름 ·
                                                                    UI 가 입력을 먹은 프레임 = false. "play.action.<id>" 는 그대로 PlayerAction
ctx.pointerX() · pointerY(): number                                  커서의 월드 좌표 (커서가 UI 위면 0)
ctx.send(signal: string, value: i32): void                           서버에 PlayerSignal 명령 — 선언 · 범위 · perTick · 역할은 서버가 판정 (11
                                                                    6.1장). 프레임마다 8 개 (넘으면 버리고 센다 — droppedOutputs)
ctx.playSound(id: string): void                                      소리 이벤트 — 앱이 가져가 센다 (v0.5 는 소리 없음 · 출력은 v0.6, ADR-0095).
                                                                    프레임마다 32 개
ctx.playSoundAt(id: string, x: number, y: number): void              위치 소리 (v0.12 RT-06-15, ADR-0159) — 월드 좌표, 리스너 = 카메라
                                                                    가운데 (좌우 패닝 16 단위 · 거리 감쇠). playSound 와 합쳐 프레임마다 32
ctx.stopSound(id: string): void                                      그 id 로 낸 소리 (반복 — sounds.json "loop") 를 모두 멈춘다
ctx.setVolume(bus: string, volume: number): void                     버스 볼륨 "master" · "sfx" · "ambient" · "ui", 0 ~ 1 (자른다 · 모르는
                                                                    버스는 아무 일 없음, 저장하지 않는다 — 시작 값은 client.json "audio").
                                                                    재생 · 멈춤 · 볼륨은 한 줄 — 부른 차례로
ctx.playAnimation(e: Entity, state: string): void                   개체의 애니메이터 (Prefab render.animator) 를 그 상태로 — 전이 없이
                                                                    처음부터 (v0.12 RT-06-14, ADR-0157). 없는 상태 · 애니메이터면 아무 일
                                                                    없음, 프레임마다 256 개 (넘으면 버리고 센다). 보이는 것만 바꾼다
ctx.setUi(key: string, value: number) · setUiText(key, text: string)  게임 UI 의 "var:<key>" 바인딩 값 (v0.7 M3-T4 — 20 2.5). 값은 다음 set
                                                                    까지 남는다 (세션의 표 — 키 256 개). 글자 256 바이트
ctx.showUi(document: string, visible: boolean): void                게임 UI 문서 ("<팩>.<이름>") 를 보이거나 숨긴다 (v0.7 M3-T4)
                                                                    — 셋 다 프레임마다 합쳐 64 개 (넘으면 버리고 센다 — droppedOutputs)
ctx.uiText(key: string): string                                      문자열 표의 글 (v0.7 M4-T1 — 20 5장): 사용자 로케일 → 언어 → 팩의
                                                                    기본 표, 없으면 키 그대로 (앱 로그에 경고 한 번). "{0}" 은 그대로
ctx.uiFormat(key: string, arg0: string, arg1: string): string        같은 글에 {0} = arg0 · {1} = arg1 (수는 "" + n). 결과 1 KiB 까지.
                                                                    둘 다 읽기 (Capability Ui) — 프레임 개수 제한 없음 (연료 2)
ctx.uiVar(key: string): number · uiVarText(key: string): string    게임 UI "var:<key>" 읽기 (v0.7 NG-06 (2) — ADR-0104): 컨트롤 (글자 칸 ·
                                                                    slider …) 과 setUi 가 쓴 값, 지난 프레임까지. uiVar = 수 (참거짓 1 · 0,
                                                                    글자 · 없음 0), uiVarText = 글자 (수는 보이는 글자, 없음 "", 1 KiB 까지)
Capability                                                           InputRead · ClientSend · Sound · Ui (onUpdate 가 허락 — 26장, Ui 는 v0.7)
트랩                                                                 트랩난 호출의 신호 · 소리 · UI 값은 내보내지 않는다 (표시와 같은 규칙)
결정성                                                               시뮬레이션 밖 — 서버에 닿는 것은 PlayerSignal 명령뿐 (리플레이에 남는다)
```

### 21.2 수명주기 · onLateUpdate (v0.10 RT-06-7 조각 1 — `core/script/ClientScriptSystems`, `apps/client/NetworkSession`, [ADR-0140](adr/0140-client-script-lifecycle-session.md))

```ts
export default defineSystem({
  id: "rpg.hud.round",
  domain: "client",
  onStart(ctx) { ctx.showUi("rpg.hud", true); ctx.setUi("rpg.frames", 0) },    // 세션의 첫 프레임 — 모든 onUpdate 앞
  onUpdate(ctx) { ctx.setUi("rpg.frames", ctx.uiVar("rpg.frames") + 1) },
  onLateUpdate(ctx) { ctx.setUi("rpg.tick", ctx.tick) },                         // 모든 시스템의 onUpdate 뒤
  onStop(ctx) { ctx.showUi("rpg.hud", false) },                                  // 월드가 바뀌거나 접속이 끝날 때
});
```

```text
세션       복제 월드 하나 (NetworkSession 이 정한다): 그 월드에 첫 스냅숏이 적용된 프레임에 시작, 복제 월드가 바뀌면 (다시 접속 ·
           불러오기 · 재시작 · 테스트 플레이) · 콘텐츠가 바뀌면 (오버레이 · client 시스템이 없어짐) · 접속이 끝나면 끝. 같은 콘텐츠로 월드만
           바뀌면 실행기는 그대로 새 세션 (꺼짐 · 통계는 접속의 메모리)
차례       세션의 첫 프레임: 모든 시스템의 onStart → 모든 onUpdate → 모든 onLateUpdate. 그 뒤 프레임: 모든 onUpdate → 모든 onLateUpdate.
           세션 끝: 모든 onStop (시작한 세션만 · 한 번). 시스템 차례는 (팩 순서, id)
onStop     월드 없이 — 질의는 빈 목록 · tick 0 · frame 은 마지막 프레임 (월드가 아직 있으면 — 접속 끝 · 콘텐츠 바뀜 — 그 월드). 내보낸
           UI 값은 적용한다. 끝에 읽을 값은 onUpdate 에서 UI 변수에 둔다
Capability onStart · onStop · onLateUpdate = 읽기 (read · has · query) · 시간 (tick · frame · dt) · 표시 (label · print) · UI (setUi ·
           setUiText · showUi · uiText · uiFormat · uiVar · uiVarText). keyDown · pointerX · send · playSound 는 onUpdate 만 — 콜백
           몸에서 바로 부르면 S404, 도우미 함수 안이면 실행 검사가 HostError (트랩 — 그 호출의 표시 · UI 를 버린다)
예산       같은 프레임 연료 (모든 콜백 합 kFrameFuel) · 호출 연료 · 트랩 정책 (콜백을 가리지 않고 이어진 트랩 3 번 = 끔 — 꺼진 시스템은
           onStop 도 없다). 통계 (호출 · 연료) 는 콜백의 합
onEvent    ✅ 조각 2 — 21.3 (복제된 서버 이벤트, ADR-0141)
```

### 21.3 onEvent — 복제된 서버 이벤트 (v0.10 RT-06-7 조각 2 — `core/simulation/ClientGameEvents.hpp`, GameEvents 프로토콜 19, [ADR-0141](adr/0141-client-onevent-replicated-game-events-protocol-19.md))

```ts
export default defineSystem({
  id: "rpg.fx",
  domain: "client",
  events: { death: { tags: { any: ["monster"] } }, score: {} },
  eventsPerTick: 32,                                   // client 는 프레임마다
  onEvent(ctx, e) {
    if (e.kind === GameEventKind.Death) ctx.playSound("rpg.poof");
    if (e.kind === GameEventKind.Score) ctx.setUi(`rpg.score${e.team}`, e.value);
  },
});
```

```text
종류       death · spawn · score · action · signal — GameEvent 칸은 서버 onEvent 와 같다 (18장). entity = spawn 의 개체 (그 프레임의 복제
           월드에 있으면 — 없으면 null), targets = action 대상 중 복제 월드에 있는 것. areaEnter 는 S426 (서버가 판정해 신호 · 컴포넌트로),
           timer 는 서버만 (client 의 onEvent 는 구독이 있어야 한다 — 없으면 S426)
흐름       서버 17d 가 client 구독 종류의 그 틱 사실을 모은다 (해시 · 세이브 밖, 틱 256 — 넘으면 새 것 버림) → GameEvents (08 5장) → 클라이언트
           큐 (1024) → 복제 월드가 그 틱에 닿은 프레임 → onEvent. 태그 거르기 · 예산은 클라이언트
차례       (첫 프레임이면 onStart) → onEvent (시스템 → 구독 종류 → 받은 차례 = 틱 차례) → onUpdate → onLateUpdate
예산       시스템마다 프레임에 eventsPerTick (기본 256) · 모두 4096 — 넘으면 건너뛰고 센다. 프레임 연료 · 트랩 정책은 다른 콜백과 같다
Capability 읽기 · 시간 · 표시 · UI · 소리 — send · 입력은 onUpdate
[계획]     관심 영역으로 거르기 (먼 곳의 이벤트 — 정보 노출), 스크립트가 보내는 사용자 이벤트
```

### 21.4 onAction — 게임 키의 눌림 · 뗌 (v0.10 RT-06-8 조각 1 — `core/script/ClientScriptSystems`, [ADR-0142](adr/0142-client-onaction-action-event.md))

```ts
export default defineSystem({
  id: "rpg.input",
  domain: "client",
  onAction(ctx, a) {                                   // a: ActionEvent { action, pressed, x, y }
    if (a.action === "jump" && a.pressed) ctx.send("rpg.jump", 1);
    if (a.action === "aim") ctx.setUi("rpg.aiming", a.pressed ? 1 : 0);
  },
});
```

```text
언제       프레임마다 onStart → onEvent → onAction → onUpdate → onLateUpdate. 시스템 차례 → 키 이름 차례, 눌림 (pressed true) · 뗌
           (false), 한 프레임에 눌렀다 떼면 둘. 눌린 채 (변화 없음) 는 부르지 않는다
키         팩 presentation/input.json 의 "play.<이름>" (keyDown 과 같은 이름 — play.action.<id> 는 "action.<id>"). UI 가 키보드를 잡은
           프레임은 없다. 게임 UI 의 메뉴 · 모달이 보이면 "game" 키는 먹힌다 — 팩 input.json 의 contexts (07 5장, ADR-0143),
           눌린 채 먹히면 뗌 (pressed false) 한 번. keyDown · keyPressed · keyReleased 도 같은 규칙
x · y      커서의 월드 자리 (UI 위면 0)
Capability onUpdate 와 같다 — 읽기 · 시간 · 표시 · 입력 · send · UI · 소리
형식       .sbc 형식 14 (onAction), Host 지문 0x339421f28fd42c1c (ActionEvent 칸)
```

### 21.5 onRender · 그리기 (v0.11 RT-06-9 — `core/script/ClientScriptHost` · `apps/client/presentation/ScriptDraws`, [ADR-0152](adr/0152-client-onrender-draw-api.md))

```ts
export default defineSystem({
  id: "hud.aim",
  domain: "client",
  onRender(ctx) {                                  // 모든 onLateUpdate 뒤 — 그리기 명령만
    ctx.drawColor(0xFFCC00FF)                      // 0xRRGGBBAA (호출마다 흰색에서)
    for (const e of ctx.query(Mana)) {
      const t = ctx.read(e, Transform)
      if (t !== null) { ctx.drawCircle(t.position.x, t.position.y, 1.5); ctx.drawText(t.position.x, t.position.y + 1, "!") }
    }
  },
})
```

```text
언제       프레임마다 onStart → onEvent → onAction → onUpdate → onLateUpdate → onRender (시스템 차례). 그 프레임만 보인다
함수       ctx.drawColor(rgba) · drawLine(x0, y0, x1, y1) · drawCircle(x, y, r) · drawRect(x0, y0, x1, y1) · drawText(x, y, text) — 월드 좌표
허락       EcsRead · Draw 만 — print · label · setUi · send · playSound · 시간은 S404 (도우미 함수면 HostError), Draw 는 onRender 에서만
상한       모든 시스템 합 프레임 1,024 개 — 넘으면 버리고 센다 (host().droppedDraws, 트랩 아님). 좌표 유한 · ±1e9, 반지름 0 ~ 10,000,
           색 0 ~ 0xFFFFFFFF 정수 (밖 = HostError — 그 호출의 그리기를 다 버린다), 글자 256 바이트
화면       선 · 원 (32 마디) · 사각형 → RenderWorld::script (DebugPass 의 LinePass — 2 픽셀, 줌과 무관), 글자 → ImGui 배경 목록 (자리 가운데).
           화면 좌표 · 채운 도형은 없다 (HUD 는 게임 UI 문서)
형식       .sbc 형식 16 (onRender), Host 지문 0xd9bce63b33f33c2b (client.draw* 다섯)
```

## 22. 스크립트 프로파일 (v0.3 M5-T4 — `core/script/ScriptClock`, ServerStats, `apps/client/ui/ScriptPanel`, ADR-0068)

```text
시계       ScriptClock = u64 (*)() noexcept (단조 나노초). 엔진 (core) 은 시계를 모른다 — 부르는 쪽이 넣는다: GenesyraServer · 로컬 서버
           (ServerHost 가 단계마다 그 월드에 — SimulationWorld::setScriptClock, 다시 만든 어댑터에도), 클라이언트 (NetworkSession →
           ClientScriptSystems::setClock). sbx_sim_check · 시험 · 리플레이는 넣지 않는다. 시계가 있으면 호출마다 앞뒤를 재어
           통계에만 더한다 (nanos · maxNanos, 틱 · 프레임 통계의 nanos) — 어떤 분기도 시간을 보지 않는다 (04): 결과 · WorldHash ·
           세이브 · 복제는 시계가 있든 없든 같다 (시험이 본다)
서버 표    ServerStats (1 초마다 — 08 5장, 프로토콜 14) 끝에 windowSeconds · 시스템마다 (실행 순서, 64 줄까지 · 넘으면 scriptsOmitted):
           id · 창의 호출 · 연료 · 시간 (앞 통계 뒤의 누적 차이 — 어댑터를 다시 만들어 누적이 줄면 0 부터) · 누적 트랩 · 예산 ·
           건너뜀 · 최대 연료 · 최대 시간 · 꺼짐. 모든 접속자에게
클라이언트 IWorldSession::scriptProfile = 서버 표 + client 시스템의 최근 1 초 (실제 시간 창 — kClientProfileWindow). 줄 =
           호출/초 · 연료/호출 · ms/초 · ms/호출 · 최대 ms · 최대 연료 · 트랩 · 예산 · 건너뜀 · 꺼짐 (scriptProfileRow)
패널       "스크립트 프로파일" (패널이 보일 때만, 서버 · 클라이언트 표 — 10 9장). 스크립트 시스템이 없으면 그리지 않는다
끝 줄      시계가 있으면 시스템마다 " · 시간 <합> ms · 최대 <호출 하나> ms" (GenesyraServer · GenesyraClient 헤드리스).
           sbx_net_probe 는 받은 서버 표를 줄마다
측정 예    (Windows MSVC Debug, 2026-10-27 — 스크래치 clientroot: 생태계 + Mana 스크립트) 서버 eco.mana.regen 호출 하나 약 1.3 ~
           1.5 ms · 연료 약 4,550 (토끼 약 75), 클라이언트 eco.hud 프레임 하나 약 2.2 ms (글자 75). Debug 라 Release 보다 몇 배 느리다
함수별     ✅ v0.9 M6-T4 (ADR-0125) vm::FunctionProfile {calls, selfFuel} — 자기 연료를 프레임이 바뀔 때만 나눈다 (들어감 · RET · 호출 끝),
           호출 하나의 합 = fuelUsed (트랩 · 연료 끝 · 내장 콜백 포함). 연료라 결정적 · 늘 켬 (sbx_bench 잡음 안 — ADR-0125 측정).
           collectFunctionProfile → 자기 연료 상위 (자리 = 함수 선언 "<팩>/scripts/a.ts:8:3 (onTick)"), ServerStats 함수 표 (프로토콜 18 —
           16 줄 · 합), "스크립트 프로파일" 창의 서버 · 클라이언트 함수 표 (호출 · 자기 연료 · 몫 · 연료/호출), GenesyraServer 끝 줄 상위 5
[계획]     포함 연료 · 호출 그래프, 함수별 시간, 기록 그래프, 패널에서 시스템 끄고 켜기 (sbx_bench 스크립트 단계는 M6-T2 — 24장)
```

## 23. 데모 samples/mana_regen (v0.3 M6-T1 — ADR-0069, [README](../samples/mana_regen/README.md))

```text
게임       생태계 + 토끼마다 마나 (게임 모드 없음). content/ecosystem/scripts/ mana.ts (eco.mana {current · max · regen}) ·
           regen.ts (server — 15 틱마다 채움, 10 초마다 로그) · newborn.ts (server — spawn 이벤트, 마나 50) · hud.ts (client — 토끼 위
           값 · "스크립트" 칸). 행동 eco.energize (R — 조건 target.eco.mana.current >= 30, 효과 마나 −30 · 기운 +30)
만든 길    스크립트 · Prefab 의 eco.mana 를 넣은 콘텐츠 루트로 sbx new --from ecosystem_small --content-root <루트> — 시작 월드의 토끼가
           처음부터 마나를 가진다
검증       CTest sample_mana_regen: 자동 플레이 (8 배속 · 기운 주기 20 번 · 1800 틱) 를 헤드리스 서버 · 로컬 플레이 · 패키지로 —
           같은 "게임 결과:" 줄, 서버 끝 줄 "스크립트 eco.mana.regen: 호출 120 · 트랩 0", 클라이언트 끝 줄의 eco.mana.hud.
           unit_core test_mana_regen_sample: 두 번 같다 · 기운 주기 13 번 받아들여짐 (측정 — 이 툴체인), 세이브 (틱 907) → 로드 →
           이어 돌린 해시 = 곧장, 로컬 세션 — 멈춘 뒤 복제 월드의 마나 바이트 = 서버, client 글자 수 = 마나 개체 수, Inspector 값 ·
           편집 (ChangeComponent regen 7.5 → 서버 값)
측정 예    (Windows MSVC Debug, 2026-10-27) 자동 플레이 끝: tick 1801 · hash 0x51ddbf1f7d1ab7e9, 토끼 75 → 124, eco.mana.regen 호출 120 ·
           연료 합 744,258 · 최대 7,753 · 시간 합 약 280 ms (호출 하나 최대 약 5.6 ms)
```

## 24. 보호 시험 · 벤치 (v0.3 M6-T2 — `tests/unit/script/test_script_protection`, `bench/ScriptBench`, ADR-0070)

```text
실행량     무한 루프 (OutOfFuel — 호출 연료 1,000,000) · 무한 재귀 (StackOverflow — 깊이 128) · 메모리 폭탄 (OutOfMemory — 문자열 ·
           아레나) 시스템이 쓰기를 먼저 하고 끝나지 않아도: 그 시스템만 3 번 트랩 → 꺼짐, 건강한 시스템은 매 틱, 끝 WorldHash = 그
           시스템이 없는 콘텐츠의 해시 (트랩난 호출의 쓰기는 하나도 남지 않는다). client 시스템도 그 시스템만 (표시 버림 · 끔).
           실행 파일: 생태계 + 마나 스크립트 + 무한 루프 · 메모리 폭탄의 GenesyraServer --ticks 90 --exit → 두 시스템 "꺼짐",
           틱 90 해시 0xe7f8e361bd4eb697 = 나쁜 스크립트가 없는 콘텐츠 (2026-10-27 측정, MSVC Debug)
권한       세 겹 — 검사기 (도메인 · 주인 타입), 검증기 (컴포넌트 표의 엔진 이름공간 거절 — 12장), Host (엔진 컴포넌트 ref 는 읽기 ·
           쓰기 모두 HostError)
위조       무작위 개체 핸들 · ctx (스크립트 함수를 거쳐 2,000 번) 는 HostError · 월드 그대로, 서버 Host 의 ctx · 개체는 클라이언트
           Host 에서 거절 (표지가 다르다)
바이트코드 직렬화한 모듈의 결정적 변형 3,000 개 (바이트 바꾸기 · 잘림 · 끼움) — 읽기 · 검증이 거절하거나 (측정 2,918), 검증된 변형
           (82) 의 기본 타입 함수를 모두 거절하는 Host · 연료 20,000 으로 불러도 (328 번) 죽지 않는다. 이 퍼즈가 검증기의 범위 밖 읽기
           (CALLH 결과가 Entity[] · 없는 결과 레지스터) 를 찾아 고쳤다. 한 번은 다른 씨앗으로 300,000 개 (크래시 0)
벤치       sbx_bench script.regen — 10k 개체 매 틱 질의 · 읽기 · 쓰기: 스크립트 단계 약 9.9 ms/틱 · 개체당 약 1 µs · 연료 59
           (Release — 14 7.13). 게임 스크립트는 intervalTicks 로 주기를 둔다
```
## 25. 표준 라이브러리 — 지원 매트릭스 · 의미 (v0.5 M8 — ADR-0085, `script/vm/Intrinsics`, 시험 `tests/unit/script/test_stdlib_*` · `test_script_engine_queries`, 예제 `samples/stdlib_tour`, 안내 [tutorials/stdlib](tutorials/stdlib.md), 측정 14 7.15)

상태:

- **있음** = 소스 · 시험이 있다 (v0.3 ~ v0.5 M2).
- **M8-Tn** = 그 태스크가 만든다. 끝나면 ✅ 를 붙인다.
- **Host** = 엔진 API (Host 표).
- **[계획]** = v0.5 에 넣지 않는다 (이유를 같이 적는다).

✅ 가 없는 줄은 아직 쓸 수 없고 d.ts 에도 선언하지 않는다.

### 25.1 언어 · 타입

| 기능                                                   | 상태         | 비고                                                                               |
|--------------------------------------------------------|--------------|------------------------------------------------------------------------------------|
| T[] · Array<T> · 첨자 · length · push · for-of         | 있음 (v0.3)  | 범위 밖 첨자 트랩                                                                  |
| T \| undefined · undefined 값 · x !== undefined 좁히기 | M8-T2 ✅     | null 과 다른 타입 (서로 넣을 수 없다), 표현은 같다. T \| null \| undefined 는 S331 |
| 내장 컬렉션의 new · 타입 인자                          | M8-T4 ✅ (Map · Set) · M8-T5 ✅ ("sandbox" 컬렉션) | new Map<K, V>() · new Set<T>(xs?) · new Queue<T>() … 사용자 타입의 new 는 S315      |
| 최상위 함수 참조 (콜백 인자)                           | M8-T3 ✅     | 함수 값은 내장의 콜백 인자로만 — 변수 · 필드 · 반환은 S411                         |
| 캡처 없는 화살표 (콜백 인자)                           | M8-T3 ✅     | 바깥 함수 · 바깥 화살표의 지역 이름을 쓰면 S304 (최상위 const · 함수 · enum 은 된다). 몸 = 식 또는 블록, 매개변수 타입은 문맥 (원소 · 누적 · 첨자 number) 이나 적은 타입, 반환 타입은 문맥 (predicate = boolean · reduce = 누적) 이나 추론. 숨은 최상위 함수 "<화살표 줄:칸>" 로 컴파일 |
| for-of 의 Map · Set · keys() · values()                | M8-T4 ✅     | 넣은 차례 · 살아 있는 항목을 커서로 (반복 중 넣은 것 보임 · 지운 것 건너뜀 · clear = 끝 — JS). Map 자체의 for-of ([k, v]) 는 S404 (튜플 [계획]) |
| entries() · [k, v] 구조 분해 · 튜플                    | [계획]       | 튜플 타입 (S331) · 구조 분해 (S317) 가 먼저 — keys() + get 을 쓴다                  |
| 사용자 제네릭 · 클로저 · class · 함수 값 변수          | [계획]       | 새 ADR (아레나 수명 · 캡처 복사)                                                   |

### 25.2 Array (TS 전역)

바꾸는 메서드는 그 배열을 고치고, 새 배열은 이 호출의 아레나에 만든다.

| 메서드                                                                                  | 상태  | 의미 · 연료 (기본 2 + 아래)                                                                                                                    |
|-----------------------------------------------------------------------------------------|-------|------------------------------------------------------------------------------------------------------------------------------------------------|
| length · push · 첨자 · for-of                                                           | 있음  | push 는 상한 maxArrayLength                                                                                                                    |
| pop · shift → T \| undefined, unshift(x) → 새 길이                                      | M8-T2 ✅ | 빈 배열 = undefined. shift · unshift 는 원소마다 1 (옮김). (T \| null)[] 의 pop · shift 는 S404 (null 과 undefined 를 섞는다) |
| slice(start?, end?) · concat(ys) · reverse() · fill(x, s?, e?) · copyWithin(t, s, e?)   | M8-T2 ✅ | JS 의 음수 · 범위 자르기 그대로, 원소마다 1                                                                                                     |
| splice(start, deleteCount?) → 지운 것                                                   | M8-T2 ✅ | 넣기 인자 (splice(i, n, …xs)) 는 [계획] (나머지 인자 S313) — 대신 splice + 반복                                                                 |
| indexOf · lastIndexOf · includes (x, from?)                                             | M8-T2 ✅ | indexOf = ===, includes = SameValueZero (NaN 을 찾는다 — JS), 원소마다 1                                                                        |
| join(sep?)                                                                              | M8-T2 ✅ | 원소 = String(x) 규칙 (number · i32 · boolean · string · enum 만 — 그 밖은 S404)                                                               |
| sort() — string[]                                                                       | M8-T2 ✅ | 안정. 순서 = `<` 와 같은 UTF-8 바이트 (= 코드 포인트) 순 (5장) — JS 의 UTF-16 단위 순과는 U+10000 이상 대 U+E000 ~ U+FFFF 에서만 다르다 |
| sort() — number[] · i32[] (비교자 없음)                                                 | 거절  | JS 는 문자열로 비교한다 ([10, 9, 1] → [1, 10, 9]) — S404 로 비교자 · sortNumbers 를 요구                                                         |
| sort(cmp) · find · findIndex · some · every · map · filter · reduce(f, init) · forEach  | M8-T3 ✅ | 콜백 = 함수 참조 · 캡처 없는 화살표. 콜백 매개변수는 (x) 또는 (x, i) — 세 번째 (배열) 는 [계획]. reduce 는 초기값 필수 (없으면 S405 — 빈 배열 TypeError 를 없앤다) |
| sort 의 알고리즘                                                                        | M8-T3 ✅ | 안정 병합 + 삽입 (16 이하), 최악 O(n log n), 비교마다 1 + 콜백 연료. 비교자 NaN = 0. 복사본을 정렬해 다시 쓴다. 콜백 매개변수 타입은 원소와 같은 배치 (i32 원소에 number 매개변수는 S404 — TS 보다 엄격). predicate 는 boolean 만 (TS 는 아무 값), thisArg 없음. 콜백이 배열을 줄이면 거기서 멈춘다 |

### 25.3 Map · Set (TS 전역)

| 기능                                                                                                                         | 상태   | 의미                                                                                                       |
|------------------------------------------------------------------------------------------------------------------------------|--------|------------------------------------------------------------------------------------------------------------|
| Map: set (→ 같은 Map) · get → V \| undefined · has · delete → boolean · clear · size · keys() · values() · for-of (keys)     | M8-T4 ✅ | 키 i32 · number · string · boolean · enum. 넣은 차례 반복, 다시 넣기 = 자리 그대로 · 지웠다 넣기 = 끝       |
| Set: add · has · delete · clear · size · values() · for-of · new Set(xs)                                                     | M8-T4 ✅ | 같은 규칙                                                                                                  |
| Set 연산 union · intersection · difference                                                                                   | M8-T4 ✅ | "sandbox" 함수 setUnion(a, b) · setIntersection · setDifference — 새 Set, 왼쪽 차례 다음 오른쪽 (ES2025 의 Set 메서드는 lib ES2020 에 없다) |
| 키 같음                                                                                                                      | M8-T4 ✅ | SameValueZero — NaN = NaN, -0 = +0 (+0 으로 저장). 해시 고정 (주소 · 씨앗 없음)                             |
| 반복 중 바꾸기                                                                                                               | M8-T4 ✅ | 넣기 = 끝에 보인다, 지우기 = 건너뜀, clear = 끝 (JS)                                                       |
| 연료                                                                                                                         | M8-T4 ✅ | 탐색 · 넣기 · 지우기 = 2 + 충돌 칸마다 1, 반복 원소마다 1, 늘릴 때 원소마다 1                                |
| Entity · 구조체 키, WeakMap                                                                                                  | [계획] | 핸들 수명 · 구조 같음 규칙이 먼저                                                                          |
| keys() · values() 의 쓰임                                                                                                    | M8-T4 ✅ | for-of 와 Array.from(…) 에서만 (반복자 값 · entries · forEach 는 [계획] — S404 · S406). Array.from 은 Set · m.keys() · m.values() · 배열 (복사) |
| T \| null 값의 Map.get                                                                                                       | 거절   | 결과가 null 과 undefined 를 섞는다 — S404 (값 타입을 T 로)                                                  |
| 구현                                                                                                                         | M8-T4 ✅ | 항목 (넣은 차례 · 지운 것은 자리를 지킨다) + 선형 탐사 색인 (크기 2^k, 채움 ≤ 1/2 — 넘으면 살아 있는 것으로 다시 만든다). 해시 = 고정 섞기 (i32 · bool · f64 비트 — -0 · NaN 정규화) · FNV-1a (문자열). 항목 상한 = maxArrayLength, 아레나 바이트 = 항목 17 (Map) · 9 (Set) + 색인 4 |

### 25.4 "sandbox" 컬렉션 (import { Queue } from "sandbox")

빈 컬렉션에서 꺼내거나 보면 undefined 를 돌려준다.

| 타입                                  | 상태  | 메서드                                                                                                                                       |
|---------------------------------------|-------|----------------------------------------------------------------------------------------------------------------------------------------------|
| Stack<T>                              | M8-T5 ✅ | push · pop · peek · size · clear                                                                                                             |
| Queue<T> (고리 버퍼)                  | M8-T5 ✅ | enqueue · dequeue · peek · size · clear                                                                                                      |
| Deque<T> (고리 버퍼)                  | M8-T5 ✅ | pushFront · pushBack · popFront · popBack · peekFront · peekBack · size · clear                                                               |
| PriorityQueue<T>                      | M8-T5 ✅ | push(x, priority: number) → boolean · pop · peek · peekPriority · size · clear — 작은 우선순위 먼저, 같으면 넣은 차례 (안정), NaN 우선순위는 false (넣지 않는다) |
| MinHeap · MaxHeap (number · i32 원소) | M8-T5 ✅ | insert · extractMin / extractMax · peek · size · clear                                                                                       |
| BitSet                                | M8-T5 ✅ | new BitSet(n) · set · clear · test · count · size — 범위 밖 트랩 IndexOutOfRange                                                              |
| 연료                                  | M8-T5 ✅ | 넣기 · 꺼내기 1 (+ 힙은 log n 단계마다 1), 늘릴 때 원소마다 1                                                                                 |
| 구현                                  | M8-T5 ✅ | 바이트코드 타입 Coll (종류 · 원소 — 힙 f64 · BitSet bool), 내장 21 (연산별 — 검증기가 받는 쪽의 종류를 본다). Stack · 힙 = 배열 · 이진 힙, Queue · Deque = 고리 (2^k), PriorityQueue = (원소 · 우선순위 · 넣은 차례) 힙. 늘림은 논리 용량으로 (표준 라이브러리마다 다른 vector 용량을 쓰지 않는다 — 연료 · 아레나가 플랫폼과 무관). BitSet 크기 ≤ 2^24 |
| 힙의 전순서                           | M8-T5 ✅ | MinHeap: -0 < +0, NaN 은 가장 크다 (MaxHeap 은 거꾸로 — NaN 먼저). i32 를 넣으면 number |

### 25.5 알고리즘 · 수학 · vec2 ("sandbox")

| 기능                                                                                                                                            | 상태      | 비고                                                                                                                       |
|-------------------------------------------------------------------------------------------------------------------------------------------------|-----------|----------------------------------------------------------------------------------------------------------------------------|
| sortNumbers(xs) (number · i32 배열 — 같은 배열을 돌려준다)                                                                                       | M8-T6 ✅  | 안정, 전순서 (-0 < +0, NaN 은 끝 — MinHeap 과 같다). 내림차순은 sortNumbers 뒤 reverse                                       |
| binarySearch · lowerBound · upperBound (오름차순 number · i32 · string 배열)                                                                   | M8-T6 ✅  | `<` 순서 (문자열은 UTF-8 바이트), 없으면 binarySearch = -1, 비교마다 연료 1                                                 |
| sum · average (빈 = NaN) · minOf · maxOf (빈 = undefined, NaN 이 있으면 NaN, min(-0, +0) = -0) · countIf(xs, f) · prefixSum                     | M8-T6 ✅  | sum 은 차례대로 더한다 (f64 결합 순서 고정), i32 배열도 number 로 더한다. minOf · maxOf 는 원소 타입 그대로 (i32 배열 → i32) |
| rotate(xs, k) (왼쪽 k — 음수는 오른쪽, 길이로 나눈 나머지) · unique(xs) (첫 차례 유지 · Set 과 같은 같음) · partition(xs, f) (안정 — 참의 수)     | M8-T6 ✅  | rotate · partition 은 그 배열을 바꾼다, unique 는 새 배열 (키 타입 원소만)                                                    |
| shuffle(xs, seed: i32)                                                                                                                          | M8-T6 ✅  | SplitMix64 (씨앗 = u32) → Fisher–Yates (j = next mod (i + 1)) — 같은 씨앗 = 같은 차례. 씨앗은 ctx.randomInt (Math.random 없음) |
| clamp (셋 다 i32 · 정수 상수면 i32) · lerp (t 를 자르지 않는다) · inverseLerp (a = b 면 0) · smoothstep · smootherstep (GLSL, 가장자리가 같으면 계단) · repeat · pingPong (Unity) · approximately · degToRad · radToDeg | M8-T6 ✅ | f64. approximately = 같거나 |a − b| ≤ max(1e-12, 1e-6 · max(|a|, |b|)), NaN 은 거짓 |
| vec2.add · sub · mul(a, s) · div(a, s) · dot · cross · length · lengthSq · distance · distanceSq · normalize · lerp · angle · rotate · reflect   | M8-T6 ✅  | 새 Vec2 값 ({ x, y } 모양이면 사용자 interface 도). 0 벡터 normalize = (0, 0), div 0 = JS (±Infinity · NaN), angle = atan2(y, x), rotate = 반시계 라디안, reflect 의 n 은 단위 벡터로 |
| quick · heap · insertion 정렬을 이름으로 고르기                                                                                                 | [계획]    | 기본 sort 가 안정 · 최악 O(n log n) — 따로 고를 이유가 측정으로 보이면                                                      |

### 25.6 그래프 ("sandbox")

스크립트 안의 그래프다. 월드 경로 탐색 (core/path) 과는 따로다. 바이트코드는 컬렉션 Coll 의 종류 Graph (원소 칸 = i32).

| 기능                                                                                              | 상태     | 비고                                                                                                     |
|---------------------------------------------------------------------------------------------------|----------|----------------------------------------------------------------------------------------------------------|
| new Graph(n, directed) · addEdge(a, b, w = 1) → boolean · neighbors(a) · size                     | M8-T7 ✅ | 음수 · NaN · 무한 가중치 = false (넣지 않음), 없는 노드 트랩 IndexOutOfRange. 이웃 = 넣은 차례 (무방향은 양쪽에) |
| bfs(start) · dfs(start) → 방문 순서                                                               | M8-T7 ✅ | 이웃 차례 — dfs 는 재귀 앞 순서와 같다 (스택에 이웃을 거꾸로, 꺼낼 때 방문)                                 |
| dijkstra(start) → 거리 배열 (닿지 않음 = Infinity) · pathTo(start, goal) → 노드 배열 \| undefined | M8-T7 ✅ | (거리, 노드) 가 작은 것부터 꺼낸다, 처음으로 짧아진 간선을 지킨다 (같은 거리는 바꾸지 않는다)              |
| astar(start, goal, xs, ys) (노드 자리 → 유클리드 휴리스틱)                                        | M8-T7 ✅ | (f, h, 노드) 가 작은 것부터. 자리 배열이 노드 수보다 짧으면 트랩. 최단은 간선 가중치 ≥ 유클리드 거리일 때    |
| topoSort() → 배열 \| undefined (순환) · components() → 노드마다 성분 번호                         | M8-T7 ✅ | Kahn (작은 번호 먼저), 성분은 약한 연결 (방향 무시) — 번호 = 가장 작은 노드가 처음 나온 차례                  |
| 연료 · 상한                                                                                       | M8-T7 ✅ | 방문 · 간선 · 큐 연산마다 1 (일의 양에 비례), 노드 ≤ 65,536 · 간선 칸 ≤ 1,048,576, 아레나 = 노드 24 · 간선 16 바이트 |
| 가중치 바꾸기 · 간선 지우기 · 사용자 휴리스틱 콜백                                                   | [계획]   | 필요가 보이면 (콜백 휴리스틱은 함수 참조로 된다 — 연료 규칙 그대로)                                         |

### 25.7 엔진 API (Host 표 — 서버만)

| 기능                                                                                                     | 상태                  | 비고                                                                                                                                   |
|----------------------------------------------------------------------------------------------------------|-----------------------|----------------------------------------------------------------------------------------------------------------------------------------|
| ctx.near · nearWith (반경)                                                                               | 있음 (M2-T4)          | saveId 순, 반경 ≤ 128, ≤ 1,024                                                                                                         |
| ctx.nearest(x, y, r) → Entity \| null · kNearest(x, y, r, k) → Entity[] · inBox(minX, minY, maxX, maxY) | M8-T8 ✅ Host          | 같은 단계 4 색인 (틱 처음의 위치). nearest · kNearest = (거리², saveId) 가 작은 차례 (거리² 는 색인 위치로 f64 에서), k 0 ~ 1,024. inBox = 경계 포함 · saveId 순 · 한 변 ≤ 256 · ≤ 1,024 개. 후보마다 연료 1 |
| ctx.requestPath(e, x, y) → boolean · pathState(e) → i32 · pathPoints(e) → number[] · cancelPath(e)      | M8-T8 ✅ Host          | 개체의 ai.path 를 쓴다 (새 요청 표를 두지 않는다 — 세이브 · 로드 · 리플레이 · 틱 예산을 엔진 경로 흐름 그대로, 03 7.1): 호출 끝에 Pending (트랩이면 버림) → 다음 틱 단계 8 이 saveId 순 · 틱 예산 (64) 으로 제출 → 그다음 틱 단계 5 결과 (Following 3 · 길 없음 4). 요청 "id" = 개체 (개체마다 하나 — 새 요청이 옛것을 바꾼다). ai.path 가 없으면 false, 상태 -1. pathPoints = [x0, y0, …] (새 배열, ABI NumberList). 호출마다 요청 · 취소 256 개까지 |
| ctx.raycast(x0, y0, x1, y1) → Entity \| null · ctx.overlap(x, y, r) → Entity[] · ctx.shapeCast(x0, y0, x1, y1, r) → Entity \| null (v0.12 RT-06-6 — 반지름 r 의 원 쓸기 = 각 원을 r 만큼 키운 raycast, r 0 ~ 32, ADR-0155) | M8-T8 ✅ Host          | core.collider 원 (반지름 ≤ 2) 만 — 위치는 단계 4 색인, 반지름은 지금 값. raycast = 선분이 처음 닿는 원 (매개변수 t, 같으면 saveId, 시작점이 원 안이면 t = 0), 길이 ≤ 256. overlap = 거리 ≤ r + 반지름, saveId 순, r ≤ 128 · ≤ 1,024 개. layer · mask 거르기 · 연속 충돌 · 물리 반응은 [계획] |

### 25.8 결정론 · 예산 (모든 줄에 — ADR-0085 7 · 8 · 9)

```text
같은 입력 = 같은 WorldHash · 세이브 → 로드 · 리플레이 · 워커 수와 무관. 반복 · 동점 · 해시 고정, OS 시간 · 주소 · 무작위 씨앗 없음
아레나      컬렉션 · 새 배열은 이 호출의 아레나 (다음 호출이 버린다) — 틱을 넘는 상태는 컴포넌트에. 늘린 용량을 바이트로 센다
연료        내장이 원소 · 비교 · 이동 · 해시 탐색 · 방문마다 낸다, 콜백은 자기 명령 연료 — 내장으로 연료를 피할 수 없다
트랩        내장 안의 트랩 (콜백 트랩 · 연료 · 메모리) = 그 호출의 트랩 — 쓰기 버림 (ADR-0064)
```

## 26. 콜백 표 · Capability · 예약 콜백 (v0.5 M2-T7 ✅ 계약 — `script/api/Callbacks`, Runtime v2 — [22](22-RUNTIME-V2.md) 3장, [ADR-0086](adr/0086-runtime-architecture-v2.md))

```text
지금          server onStart · onTick (16b) · onEvent · onStop (17d), client onUpdate — 바꾸지 않는다. client onStart · onLateUpdate ·
              onStop ✅ v0.10 RT-06-7 조각 1 (21.2, ADR-0140 — 예약을 풀었다) · client onEvent ✅ 조각 2 (21.3, ADR-0141) ·
              client onAction ✅ v0.10 RT-06-8 조각 1 (21.4, ADR-0142) · server onPrePhysics ✅ v0.11 RT-06-2 (17.1, ADR-0148) ·
              client onRender ✅ v0.11 RT-06-9 (21.5, ADR-0152)
✅ v0.5 M2-T7 계약 — script/api/Callbacks kCallbacks: 콜백마다 (이름 · 도메인 · Active | Planned · 버전 · 허락 Capability). 예약 (Planned):
              server onPrePhysics (v0.6), client onRender (v0.6) · onTick (v0.7) —
              쓰면 S426 "<이름> 는 <도메인> 시스템의 예약된 콜백 이름이다 — [계획 vX]" (다른 도메인의 예약 이름도), onPostPhysics 는 S426
              "두지 않는다" (onTick 이 물리 뒤). Host 표 capability 열 (HostCapability — EcsRead · EcsWrite · Structural · Random · Time · Log ·
              Display, 예약: PhysicsCommand · InputRead · ClientSend · Ui · Draw · Sound · NetworkIo · WorkerTask) — 정규 서명 · 지문에 든다
              (kHostApiVersion 1 그대로). 실행 검사 ✅ v0.10 RT-06-1 (ADR-0137): 호출 토큰에 콜백 이름 · 허락 집합, Host 호출마다 비교 —
              밖이면 HostError (v0.10 전의 콜백은 그 도메인의 모든 Host 함수를 허락 — 막는 것은 새 콜백부터). 검사기 겹 ✅ v0.10 RT-06-7:
              콜백 메서드 몸에서 ctx 로 바로 부른 함수가 허락 밖이면 S404 (도우미 함수는 실행 검사만). 매니페스트 network.model (18 5.2 —
              "snapshot" 만, "predicted" 는 P2 [계획 v0.7])
✅ v0.11      server onPrePhysics (8b — RT-06-2) · client onRender (Draw 만 — RT-06-9, 21.5), 단계 밖 호출은 검사기 S404 +
              실행 HostError (호출 토큰 — 실행 쪽 ✅ RT-06-1). 타이머 ✅ v0.10 RT-06-10 조각 1 (ctx.after · every · cancelTimer →
              onEvent Timer, ADR-0138 — 16.2 · 18장) · defineState ✅ v0.10 RT-06-10 조각 2
              (ctx.state · setState, ADR-0139 — 16.2)
[계획 v0.7]   client onTick (고정 Tick — predicted 게임만, ADR-0087)
[계획 v0.8]   onEvent "response" · "socket" (NetworkModule — 서버만)
Context 타입   콜백마다 TS 타입 하나 (ServerPrePhysicsContext · ClientActionContext · ClientRenderContext · ClientTickContext) =
              Capability 조합. ABI 타입은 ServerContext · ClientContext 둘 그대로 — .sbc 형식 영향 없음
```
