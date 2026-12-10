# STM32F411 레지스터 맵 실습

`GPIO_interrupt_UASRT` 실습을 바탕으로, `Register_Test`에서 GPIO·SYSCFG·EXTI·USART의 레지스터 배치를 직접 구조체로 표현했다. 헤더에서 주변장치 주소를 구조체에 연결하고, `main.c`에서 `GPIOC_SET->MODER`처럼 접근해 핀 설정에 필요한 값을 직접 쓴다. [레지스터 정의](../../examples/Register_Test/Core/Inc/main.h) · [기존 인터럽트·UART 실습](../../examples/GPIO_interrupt_UASRT/Core/Src/main.c)

## 주소와 비트 위치

레지스터의 주소는 **주변장치의 베이스 주소 + 레지스터 오프셋**으로 계산한다. 예를 들어 RCC의 베이스 주소는 `0x40023800`이고 `AHB1ENR`의 오프셋은 `0x30`이므로, `RCC_AHB1ENR`에 접근하면 `0x40023830`을 읽거나 쓴다.

```c
#define RCC_AHB1ENR (*(volatile uint32_t *)(RCC_BASE + 0x30UL))
```

`uint32_t`는 32비트 부호 없는 타입이다. `volatile`은 읽기와 쓰기가 실제 레지스터 접근으로 남도록 한다. 버튼을 읽는 `IDR`은 하드웨어가 값을 바꾸고 C 코드에서는 읽기만 하므로 `volatile const uint32_t`로 선언했다.

핀은 레지스터 안의 비트로 고른다. GPIOC의 `MODER` 주소는 포트 전체에서 하나이고, 핀마다 두 비트씩 사용한다. 그래서 PC0은 `[1:0]`, PC1은 `[3:2]`를 쓰고, 필드의 시작 위치는 `핀 번호 × 2`다.

## `main.h`에 정의한 레지스터 맵

| 주변장치 | 베이스 주소 | 현재 접근 방식 |
| --- | --- | --- |
| RCC | `0x40023800` | `RCC_AHB1ENR` (`+0x30`), `RCC_APB1ENR` (`+0x40`), `RCC_APB2ENR` (`+0x44`) |
| GPIOB | `0x40020400` | `GPIOB_SET` → `GPIORegisterMap` |
| GPIOC | `0x40020800` | `GPIOC_SET` → `GPIORegisterMap` |
| SYSCFG | `0x40013800` | `SYSCFG_SET` → `SYSCFGRegisterMap` |
| EXTI | `0x40013C00` | `EXTI_SET` → `EXTIRegisterMap` |
| NVIC | `0xE000E100` | CMSIS의 `NVIC` → `NVIC_Type` |
| USART2 | `0x40004400` | `USART2_SET` → `USARTRegisterMap` |

- **GPIO** — 포트별로 베이스 주소만 다르므로 `GPIORegisterMap`을 공유한다. `MODER`는 `+0x00`, `PUPDR`는 `+0x0C`, `IDR`은 `+0x10`, `BSRR`은 `+0x18`이다. `AFRL`과 `AFRH`는 각각 `+0x20`, `+0x24`다.
- **SYSCFG** — `EXTICR1`부터 `EXTICR4`까지 `+0x08`부터 `+0x14`에 있다. `RESERVED[2]`가 `+0x18`, `+0x1C`를 채워 `CMPCR`이 `+0x20`에 오도록 한다.
- **EXTI** — `IMR`, `EMR`, `RTSR`, `FTSR`, `SWIER`, `PR` 순서로 `+0x00`부터 `+0x14`까지 배치된다.
- **USART** — `SR`, `DR`, `BRR`, `CR1`, `CR2`, `CR3`, `GTPR` 순서로 `+0x00`부터 `+0x18`까지 배치된다.

`main.h`의 `USER CODE BEGIN Private defines` 안에 구조체와 매크로를 두었다. `RCC_BASE`, `SYSCFG_BASE`, `EXTI_BASE`는 HAL 헤더를 통해 들어오는 CMSIS 정의를 사용한다. 구조체 타입 선언은 `} GPIORegisterMap;`처럼 세미콜론으로 끝내고, 주소를 연결하는 `GPIOC_SET` 같은 매크로는 괄호로만 닫아야 `GPIOC_SET->MODER` 형태로 쓸 수 있다. [STM32F411 CMSIS 헤더](../../examples/Register_Test/Drivers/CMSIS/Device/ST/STM32F4xx/Include/stm32f411xe.h)

## GPIO와 인터럽트 설정

### 1. GPIO 입력과 출력

`RCC_AHB1ENR`의 비트 `1`과 `2`로 GPIOB와 GPIOC의 클록을 켠다. PB0·PB1은 `MODER`에서 입력(`00`)으로 설정한다. 리셋 직후 `PUPDR`의 두 필드가 `00`이므로 `|=`로 비트 `0`과 `2`에 `1`을 쓰면 각각 풀업(`01`)이 된다. 두 핀의 `PUPDR[3:0]` 값은 `0x5`다. 핀의 현재 레벨은 `IDR`의 비트 `0`, `1`로 읽을 수 있다.

PC0은 리셋 직후의 푸시풀 설정을 사용하고 `MODER`의 `[1:0]`을 `01`로 설정해 출력으로 쓴다. `BSRR`의 비트 `0`에 `1`을 쓰면 PC0이 HIGH, 비트 `16`에 `1`을 쓰면 LOW가 된다. 초기화에서는 PC0을 LOW로 둔다.

```c
GPIOC_SET->MODER = (GPIOC_SET->MODER & ~3UL) | 1UL;
GPIOC_SET->BSRR = 1UL << 0U;   // PC0 HIGH
GPIOC_SET->BSRR = 1UL << 16U;  // PC0 LOW
```

### 2. SYSCFG로 PB0·PB1 연결

`RCC_APB2ENR`의 비트 `14`로 SYSCFG 클록을 켠다. EXTI 라인 번호는 핀 번호를 결정하고, `EXTICR1`의 4비트 필드는 포트를 고른다. 리셋값 `0000`은 포트 A이고 `0001`은 포트 B다. `[3:0]`에 `0001`을 넣으면 PB0이 EXTI0에, `[7:4]`에 `0001`을 넣으면 PB1이 EXTI1에 연결된다.

```c
SYSCFG_SET->EXTICR1 |= (1UL << 0) | (1UL << 4);
```

리셋 직후에는 두 필드가 모두 `0000`이므로 위처럼 비트 OR(`|`)로 설정한다. 이미 사용 중인 핀을 다시 설정할 때는 각 4비트 필드를 먼저 지운 뒤 `0001`을 쓴다.

### 3. EXTI와 NVIC 초기화 순서

1. `EXTI_SET->IMR`의 비트 `0`, `1`을 지우고 `NVIC->ICER[0]`의 비트 `6`, `7`에 `1`을 써서 초기화 중에는 두 인터럽트 요청을 막는다.
2. `RTSR`의 비트 `0`, `1`을 지우고 `FTSR`의 같은 비트를 켠다. 풀업 버튼을 누를 때 발생하는 하강 에지(HIGH → LOW)를 감지한다.
3. `EXTI_SET->PR`의 비트 `0`, `1`과 `NVIC->ICPR[0]`의 비트 `6`, `7`에 `1`을 써서 남아 있는 펜딩을 지운다.
4. `NVIC->IP[6]`에 `0x50`, `NVIC->IP[7]`에 `0x60`을 쓴다. STM32F411은 각 바이트의 상위 4비트에 우선순위를 저장하므로 두 값은 각각 우선순위 `5`, `6`이다.
5. `EXTI_SET->IMR`에서 라인 `0`, `1`을 열고, `NVIC->ISER[0]`의 비트 `6`, `7`에 `1`을 써서 해당 IRQ를 활성화한다.

EXTI0·EXTI1의 라인 번호는 `0`, `1`이고 NVIC IRQ 번호는 `6`, `7`이다. `main.h`에서는 IRQ 번호를 `EXTI0_IRQ`, `EXTI1_IRQ`로 정의한다. 핸들러 이름은 벡터 테이블의 `EXTI0_IRQHandler()`, `EXTI1_IRQHandler()`와 일치해야 한다. [Cortex-M4 CMSIS 헤더](../../examples/Register_Test/Drivers/CMSIS/Include/core_cm4.h) · [인터럽트 벡터](../../examples/Register_Test/Core/Startup/startup_stm32f411retx.s)

### 4. 버튼을 눌렀을 때의 동작

| 버튼 | 실행되는 핸들러 | PC0 출력 |
| --- | --- | --- |
| PB0 | `EXTI0_IRQHandler()` | `BSRR` 비트 `0`에 `1`을 써서 HIGH |
| PB1 | `EXTI1_IRQHandler()` | `BSRR` 비트 `16`에 `1`을 써서 LOW |

각 핸들러는 `PR`에서 해당 라인의 펜딩을 확인하고 같은 비트에 `1`을 써서 지운다. `PR`은 에지 발생을 기록하고 `IDR`은 읽는 순간의 핀 레벨을 보여준다. PC0 출력은 다음 버튼 입력으로 변경할 때까지 유지된다. [Register_Test main.c](../../examples/Register_Test/Core/Src/main.c)

## USART2 출력 참고

`RCC_AHB1ENR`의 비트 `0`으로 GPIOA, `RCC_APB1ENR`의 비트 `17`로 USART2의 클록을 켠다. PA2(TX)와 PA3(RX)는 `MODER`에서 대체 기능(`10`), `AFRL`에서 AF7로 설정한다. 같은 GPIO 구조체로 접근할 때는 `GPIOA_SET`을 `GPIOA_BASE`에 연결하면 된다.

기존 실습에서는 `CR1`에서 16배 오버샘플링을 사용하고, **`PCLK1 = 16 MHz`일 때 `BRR = 139`**로 설정해 115200 baud로 통신한다. `CR1`의 `TE`, `RE`, `UE`를 설정한 뒤 `SR`의 `TXE`를 폴링하고 `DR`에 문자를 쓴다. PB0 인터럽트에서는 PC0을 HIGH로 하고 `HIGH`를 출력하도록 표시한다. PB1 인터럽트에서는 PC0을 LOW로 하고 `LOW`를 출력하도록 표시한다. 실제 UART 전송은 `main()`의 반복문에서 처리한다. [기존 GPIO·EXTI·USART2 구현](../../examples/GPIO_interrupt_UASRT/Core/Src/main.c)

## 현재 확인한 범위

- `Register_Test/main.h`의 구조체 네 개는 GCC로 멤버 오프셋과 베이스 주소를 CMSIS 정의와 대조했고, `->`로 접근하는 문법도 확인했다.
- `Register_Test`를 STM32용 GCC로 컴파일하고 링크했으며, ELF에서 EXTI0·EXTI1 핸들러 심볼을 확인했다.
- 보드에서 확인할 항목은 PB0을 눌렀을 때 PC0이 HIGH, PB1을 눌렀을 때 PC0이 LOW가 되는지다. 보드 검증 전에 `main()` 끝에 `while (1)`을 두어 초기화 후 대기하도록 한다.
- USART2 출력은 기존 실습에 구현돼 있으며, 현재 `Register_Test`에는 GPIO·EXTI·NVIC 초기화와 두 IRQ 핸들러가 들어 있다. [Register_Test main.c](../../examples/Register_Test/Core/Src/main.c) · [기존 인터럽트·UART 실습](../../examples/GPIO_interrupt_UASRT/Core/Src/main.c)

## 실습 사진

![Register_Test GPIO·EXTI 실습 사진](../../assets/register.png)
