<div align="center">

<img src="../icon.png" alt="Gangstar: West Coast Hustle 아이콘" width="120" height="120">

# Gangstar: West Coast Hustle PC 버전

**Windows에서 마우스와 키보드로 추억의 명작을 즐겨 보세요.**

[![PC 버전](https://img.shields.io/badge/release-v2.1.1-4de7ca?style=for-the-badge&labelColor=313f53)](https://github.com/BossKnew/Gangstar-WCH-PC-Port/releases/tag/v2.1.1)
[![플랫폼 – Windows x64](https://img.shields.io/badge/platform-Windows%20x64-8cc8eb?style=for-the-badge&labelColor=313f53)](#requirements)
[![라이선스 – MIT](https://img.shields.io/badge/license-MIT-fa99eb?style=for-the-badge&labelColor=313f53)](https://github.com/BossKnew/Gangstar-WCH-PC-Port/blob/main/LICENSE)

[English](../../README.md) | [Deutsch](README_de.md) | [Español](README_es.md) | [Français](README_fr.md) | [日本語](README_ja.md) | **[한국어](README_ko.md)** | [Português](README_pt.md) | [Русский](README_ru.md) | [简体中文](README_zh-Hans.md) | [繁體中文](README_zh-Hant.md)

<img src="../gwch-04.webp" alt="메인 메뉴" width="49%"> <img src="../gwch-03.webp" alt="부두와 대관람차를 배경으로 해변에 주차된 자동차 옆에 서 있는 주인공" width="49%">

</div>

> [!NOTE]
> [@jessicanataliagta](https://github.com/jessicanataliagta) 님과 [AndroidRecomp](https://github.com/jessicanataliagta/AndroidRecomp)에 기여해 주신 모든 분께 **특별히 감사드립니다**. 이번 PC 이식 과정에서 여러분의 작업이 큰 도움이 되었습니다.

## ✨ 주요 기능

- **최대 4K 해상도와 60 FPS**를 지원하며, 가시거리와 차량 및 보행자 밀도를 조절할 수 있습니다.
- **전역 조명(SSGI)**은 햇빛을 받은 벽에서 반사된 빛이 주변 보도를 벽 색으로 물들이는 효과를 재현합니다.
- **그림자 효과 향상**을 켜면 건물, 나무, 캐릭터, 차량이 동적 그림자를 드리우고 발밑과 타이어 아래에는 부드러운 접촉 그림자(GTAO)가 생깁니다.
- **반사 효과 향상**을 켜면 차체와 유리창에 비친 풍경은 시점에 따라 달라지고 수면에 비친 풍경은 잔물결을 따라 일렁입니다.
- 호환되는 하드웨어에서는 초해상도에 **XeSS**를 사용할 수 있습니다.
- 무설치 버전에는 필요한 그래픽 런타임이 포함되어 있어 개발 도구를 따로 설치하지 않아도 됩니다.

<a name="requirements"></a>

## 💻 시스템 요구 사항

- Windows 10 또는 11(x64) 및 Direct3D 12를 지원하는 GPU가 필요합니다.
- Android용 **Gangstar: West Coast Hustle HD 3.1.2** 정품을 직접 준비하세요. ZIP 파일에는 원본 APK와 데이터 팩이 포함되어 있지 않습니다.

## 📦 설치

1. [Releases](https://github.com/BossKnew/Gangstar-WCH-PC-Port/releases)에서 Windows x64용 ZIP 파일을 다운로드한 후 쓰기 권한이 있는 폴더에 압축을 푸세요. `libxess.dll`은 `GangstarWCH.exe`와 같은 폴더에 두세요.
2. 3.1.2 APK 파일을 `GameFiles` 폴더 안의 원하는 위치에 넣으세요. 원본 `lib/armeabi/libsanangeles.so`만 들어 있다면 파일 이름, 하위 폴더, 재서명 또는 재패키징 여부는 상관없습니다.
3. 데이터 팩의 압축을 풀어 `GameFiles` 폴더 안의 원하는 위치에 넣으세요. 중첩된 폴더나 영문이 아닌 이름의 폴더에서도 게임이 파일을 자동으로 찾습니다(예: `GameFiles\gameloft\games\gangstar`, `GameFiles\Data\Gangstar-OBB`).
4. `GangstarWCH.exe`를 실행하세요. 게임을 시작할 때마다 APK와 압축을 푼 파일이 필요하므로 그대로 두세요.

<details>
<summary>게임 파일 확인</summary>

게임 폴더에서 `.\GangstarWCH.exe --verify-files`를 실행하면 게임을 시작하지 않고도 APK 안의 핵심 라이브러리를 검사하고 메뉴 및 언어 파일을 캐시에 저장할 수 있습니다.

**지원되는 `lib/armeabi/libsanangeles.so`의 SHA-256** `fc019e42640be08f54c8689bc7539011fd003db65a29ab37b46c24ed679384a2`

</details>

## 🌐 지원 언어

**기본 설정으로 소스 코드를 빌드한 버전**은 원작과 동일하게 영어, 프랑스어, 독일어, 스페인어, 이탈리아어, 일본어, 브라질 포르투갈어 등 7개 언어를 지원합니다.

**Releases에서 배포하는 Windows 버전**에서는 한국어, 중국어 간체, 중국어 번체, 러시아어, 튀르키예어도 선택할 수 있습니다. 총 12개 언어를 지원하며 업데이트 후에도 언어 설정이 유지됩니다.

**Options → General**에서 언어를 선택하고 **OK**를 클릭하세요.

## 💾 저장 데이터 및 설정

업데이트하기 전에 실행 파일과 같은 위치에 있는 `userdata` 폴더를 백업하세요.

| 파일 | 내용 |
| --- | --- |
| `Gangstar2.sav` | 체크포인트에서 저장한 게임 진행 상황 |
| `Gangstar2.preferences` | 언어 및 게임 환경 설정 |
| `pc-settings.ini` | 화면 및 그래픽 설정 |

스크린샷과 로그 파일(`run.log`, `run.csv`)은 게임 폴더에 저장됩니다. `cache` 폴더를 삭제해도 게임을 다시 시작하면 자동으로 생성됩니다.

## 🎮 조작 방법

| 동작 | 조작 |
| --- | --- |
| 이동 또는 운전 | WASD 또는 방향키 |
| 시점 이동 / 조준 | 마우스 이동 / 마우스 오른쪽 버튼 누르고 있기 |
| 공격 | 마우스 왼쪽 버튼 또는 스페이스바 |
| 무기 변경 | 조준경을 사용하지 않을 때 마우스 휠 돌리기 |
| 조준경 배율 조절 | 마우스 휠 |
| 차량 탑승 또는 하차 | F |
| 상점에 들어가기 | 노란색 표식까지 걸어가서 E 키 누르기 |
| 미니맵 또는 라디오 조작 | Alt를 누른 채 클릭하거나 드래그 |
| 지도 / 건너뛰기 / 확인 | Tab / Backspace / Enter |
| 테두리 없는 전체 화면 전환 / BMP 형식으로 스크린샷 저장 | F11 / F12 |

조준하려면 마우스 오른쪽 버튼을 누르고 있으세요. 버튼을 떼면 조준 고정이 풀립니다. 조준 보조 기능은 화면 중앙 부근에 보이는 대상 중 가까운 대상을 우선합니다.

차량에 타지 않은 상태에서 마우스 왼쪽 버튼이나 스페이스바로 공격하면 가까운 적에게 조준이 고정될 수 있습니다. 공격을 멈추거나 마우스를 움직여도 조준은 계속 고정됩니다. 마우스 오른쪽 버튼을 눌렀다 떼면 조준 고정이 풀립니다.

창을 닫으면 게임이 종료됩니다.

## 🖥️ 화면 및 그래픽

| 메뉴 | 설정(기본값은 굵게 표시) |
| --- | --- |
| 화면 | 720p, 1080p, **1440p**, 2160p · 30 또는 **60 FPS** · **창 모드** · **수직 동기화 끄기** |
| 그래픽 | **SMAA 높음** · **이방성 필터링 16배** · **가시거리 6배** · **차량 및 보행자 밀도 2배** |
| 고급 | XeSS **끄기** / 품질 (1.5×) / 균형 (1.7×) / 성능 (2×) · 세 가지 효과 모두 **켜기** |

초해상도를 켜면 안티앨리어싱 설정을 변경할 수 없으며, HUD는 출력 해상도로 표시됩니다.

**설정 → 고급**에서 세 가지 효과를 개별적으로 켜고 끌 수 있습니다. 원본 해상도와 XeSS 모드에서 모두 사용할 수 있습니다.

기존에 앰비언트 오클루전을 켜 둔 경우 업데이트 후 그림자 효과 향상이 자동으로 켜지며 GPU 부하가 늘어날 수 있습니다.

<details>
<summary>이번 실행에만 적용되는 옵션</summary>

`--fps 30`, `--draw-distance 1`~`12`, `--traffic 1`~`4`, `--pedestrians 1`~`4`, `--haze off|light|medium|strong`, `--af off|2|4|8|16`, `--no-smaa`, `--skip-intro`, `--mute`, `--trace`.

</details>

## 🛠️ 소스 코드로 빌드하기

C++20을 지원하는 Visual Studio x64 빌드 도구, `fxc.exe`와 `rc.exe`가 포함된 Windows SDK, Python 3.10 이상(3.12에서 테스트)을 준비하세요. 위의 설치 절차에 따라 저장소 루트에 `GameFiles` 폴더를 준비한 다음 PowerShell에서 다음 명령을 실행하세요.

```powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\Build.ps1
.\bin\GangstarWCH.exe
```

<details>
<summary>XeSS SDK 및 빌드 옵션</summary>

기본 설정에서는 게임을 원본 해상도로 렌더링합니다. 초해상도를 사용하려면 Intel XeSS 공식 SDK와 라이선스 고지문을 아래 폴더에 넣고 `.\Build.ps1 -SdkRoot .\sdk`를 실행하세요.

```text
sdk/
  XeSS-SDK-3.0.2/
```

- `-Python`으로 인터프리터를 지정합니다.
- 마지막 전체 빌드 이후 C++ 호스트만 변경했다면 `-HostOnly`를 사용하세요. 코드 변환기를 수정했다면 전체 빌드를 다시 실행하세요.
- `-RebuildLanguages`는 `localization/`의 비공개 번역 시트(`strings`, `strings-TW`, `strings-KO`, `strings-RU`, `strings-TR`)와 SDK 루트의 `Fonts/`에 있는 `SourceHanSans.ttc` 및 `Rubik-VariableFont_wght.ttf` 파일을 읽습니다. 중국어 간체 및 번체 언어 팩만 다시 빌드하려면 `-RebuildChinese`를 사용하세요.
- `-Release`에는 XeSS SDK와 로컬 언어 팩 5개가 모두 필요합니다. 스크립트가 언어 팩을 검증한 후 `Release`에 12개 언어가 포함된 ZIP 파일을 생성합니다.
- 코드 변환기를 테스트하려면 가상 환경에 `unicorn==2.1.4`를 설치하고 `.\.venv\Scripts\python.exe tools\check_lift.py`를 실행하세요. 테스트는 ARM 및 Thumb 코드와 변환된 x64 코드의 실행 결과를 비교합니다.

기존 작업 환경에서는 APK와 `Gangstar-West-Coast-Hustle-HD-3.1.2-OBB` 데이터 폴더가 있는 `../GangstarWCH-Android`를 그대로 사용할 수 있습니다.

</details>

## 🧩 호환성

빌드할 때 Android 게임 라이브러리(버전 3.1.2)의 ARM 및 Thumb 명령어를 x64 명령어로 변환합니다. Windows 호스트는 Direct3D 12, XAudio2, Media Foundation을 사용합니다. Android 버전의 스토어, 결제, 통계 수집 및 웹 서비스는 비활성화되어 있습니다. 아직 전체 스토리와 모든 GPU 구성에 대한 테스트를 마치지 않았습니다.

## ⚖️ 라이선스

**[MIT 라이선스](../../LICENSE)는 이 프로젝트에서 직접 작성한 호환성 계층 코드에만 적용됩니다.** 여기에는 Windows 호스트, 코드 변환기 및 플랫폼 어댑터가 포함됩니다.

이 라이선스는 APK, 데이터 팩, 원본 및 변환된 게임 코드, 아이콘, 아트워크, 글꼴, 번역된 게임 텍스트에 대한 권리를 부여하지 않습니다. [타사 구성 요소](../../THIRD_PARTY_NOTICES.md)에는 각각의 라이선스가 적용됩니다. ZIP 파일에는 `LICENSE`와 `licenses/`가 포함되어 있습니다.

이 프로젝트는 Gameloft와 무관한 비공식 PC 이식 프로젝트입니다.
