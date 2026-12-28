# Third-party notices

The [project's MIT license](LICENSE) applies only to the original compatibility layer code written by this project's contributors. Third-party components and game materials retain their own terms. Preserve each upstream notice.

## Source included here

| Component | Use | Terms |
| --- | --- | --- |
| [stb_vorbis.c](third_party/stb_vorbis.c) 1.25 | Ogg Vorbis audio | Sean Barrett, MIT or public domain. The release includes the MIT notice. |
| [stb_image.h](third_party/stb_image.h) 2.25 | DEFLATE only, for verified APK and SWF input | Sean Barrett, MIT or public domain. Both options appear at the end of the file. |
| [SMAA](https://github.com/iryoku/smaa) | Shader, area texture and search texture | [Upstream permissive license](third_party/smaa/LICENSE.txt), including its binary-distribution clarification. Retain all five authors' notices. |

The [stb license](https://github.com/nothings/stb/blob/master/LICENSE) and the license blocks in the two files describe the alternatives. The release includes the original SMAA notice as well.

## Local build tools and optional inputs

- [pyelftools](https://github.com/eliben/pyelftools) 0.33 is public domain. Its bundled Construct parser has a separate license. [fontTools](https://github.com/fonttools/fonttools) 4.69.1 uses MIT with additional notices for external components. These Python packages are development dependencies and are absent from the portable ZIP.
- [Adobe Source Han Sans](https://github.com/adobe-fonts/source-han-sans) SC, TC and K Medium provide Chinese and Korean text and the CJK language names. See [SIL OFL 1.1](third_party/SourceHanSans-OFL.txt). The reserved font name is Source.
- [Rubik](https://github.com/googlefonts/rubik) provides Russian and Turkish text at weight 600. See [SIL OFL 1.1](third_party/Rubik-OFL.txt). The Korean, Russian and Turkish packs use static subsets named WCH UI. The font licenses apply to the corresponding font material and grant no rights to the original game fonts or translations.
- The Windows host calls platform APIs from the Windows SDK. No Microsoft compiler, Windows SDK or Android runtime is bundled.

## Graphics runtime in the full release

The release places the unmodified Windows x64 XeSS runtime next to the EXE and its terms in `licenses/`. Source checkouts contain only the host integration.

| SDK | Components | Terms to review |
| --- | --- | --- |
| Intel XeSS 3.0.2 | XeSS-SR | [Intel Simplified Software License](https://github.com/intel/xess/blob/main/LICENSE.txt) and the associated third-party programs notice. |

Review the actual SDK versions' notices, attribution, trademark approvals, redistribution conditions and applicable release notifications before publishing binaries. The bundled license files control if upstream links change.

## Design references

The local design notes credit Asphalt7-Native for the host and input layout and droidlift for ELF and JNI ideas. AndroidRecomp was also reviewed. The reference checkouts have MIT license files. Their source trees, sample games and external backends are absent from the build and distribution.

## Game materials

Gangstar West Coast Hustle, its application icon, original program, fonts, text and media remain subject to their respective owners' rights. The compiled host contains translated x64 instructions, the application icon and changes to the menu and localized resources. Players supply the original APK and extracted data. The application reconstructs its data image in memory and writes generated menu and language files into its local cache. Keep that cache private.

The Chinese text was prepared with reference to earlier community translations. Verify translation provenance and rights separately. A source license does not grant redistribution rights for these materials.
