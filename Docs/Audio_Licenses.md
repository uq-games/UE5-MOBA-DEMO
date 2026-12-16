# Phase 15 音效来源

所有原包均按 OpenGameArt 发布页的 [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) 选用。仅使用器物、环境及电子效果。未引入音乐、语音或角色发声。

| 作者 | 许可页 | 下载 | SHA-256 |
|---|---|---|---|
| rubberduck | [100-cc0-sfx-2](https://opengameart.org/content/100-cc0-sfx-2) | [原包](https://opengameart.org/sites/default/files/sfx_100_v2.zip) | `0fc61b4494e2e893c0c015ced4877b3f689c7d84a48cb61daecd7ddb52db797b` |
| rubberduck | [100-cc0-sfx](https://opengameart.org/content/100-cc0-sfx) | [原包](https://opengameart.org/sites/default/files/100-CC0-SFX_0.zip) | `a5c135878c132f1c59cca54e60061c296cd0ac27ad031ca2c41b8cd5cab3c706` |
| qubodup | [20-rustles-dry-leaves](https://opengameart.org/content/20-rustles-dry-leaves) | [原包](https://opengameart.org/sites/default/files/qubodup-rustle.7z) | `c5d7458085e9b208009388b832184bddc0045482f6fa67a1eb6ea09335bb7a43` |
| Kenney | [50-rpg-sound-effects](https://opengameart.org/content/50-rpg-sound-effects) | [原包](https://opengameart.org/sites/default/files/RPGsounds_Kenney.zip) | `3ae398ad63e293f9c450bda22d5d81c3af69c74df66fc1400f33c012c0bbc231` |
| rubberduck | [75-cc0-breaking-falling-hit-sfx](https://opengameart.org/content/75-cc0-breaking-falling-hit-sfx) | [原包](https://opengameart.org/sites/default/files/sfx_breaking_and_falling.zip) | `e6ee04d91c5f4d30cfda1260d2c9d1faf96fda36319287215fbd07bcb1a80451` |
| Kenney | [sci-fi-sounds](https://opengameart.org/content/sci-fi-sounds) | [原包](https://opengameart.org/sites/default/files/sci-fi_sounds.zip) | `119340f351a5098ad814f78719438c0da355a9ce8a4c8a3af6a8d48aa3d49e04` |
| qubodup | [swish-bamboo-stick-weapon-swhoshes](https://opengameart.org/content/swish-bamboo-stick-weapon-swhoshes) | [原包](https://opengameart.org/sites/default/files/swoshes.7z) | `2d55b26f918a4d8042e2c97a4db81392757195f5aaac9039f5ec2c557b6f11f2` |

## 工程混音

运行 `python Scripts/Build15Audio.py` 可从校验过的原包复建 `AudioSource15`。需要 Python requests、numpy、scipy、imageio-ffmpeg 和支持 7z 的 bsdtar。配方增益见 `Scripts/Audio15Catalog.py`。下表依次记录原音文件名、速度倍率与起点。DSP 包含重采样、瞬态整形、分频、短房间卷积和软限幅。

| WAV | 分轨 |
|---|---|
| W15_Swing_01 | swosh-01 ×0.647 @5ms · cloth3 ×0.752 @22ms |
| W15_Swing_02 | swosh-04 ×0.631 @5ms · cloth4 ×0.833 @22ms |
| W15_Swing_03 | swosh-07 ×0.675 @4ms · cloth1 ×0.759 @23ms |
| W15_Leap_01 | swosh-01 ×1.313 @5ms · sfx100v2_air_02 ×1.550 @5ms · knifeSlice ×1.132 @42ms |
| W15_Leap_02 | swosh-04 ×1.310 @5ms · sfx100v2_air_03 ×1.544 @6ms · knifeSlice2 ×1.259 @41ms |
| W15_Leap_03 | swosh-07 ×1.310 @5ms · sfx100v2_air_01 ×1.609 @6ms · knifeSlice ×1.203 @41ms |
| W15_Finisher_01 | bfh1_hit_01 ×0.574 @5ms · explosion ×0.681 @5ms · bfh1_metal_hit_05 ×0.977 @4ms · bfh1_rock_breaking_01 ×0.839 @33ms · bfh1_rock_falling_06 ×1.055 @119ms |
| W15_Finisher_02 | bfh1_hit_06 ×0.592 @4ms · lowFrequency_explosion_000 ×0.746 @6ms · bfh1_metal_hit_01 ×1.035 @4ms · bfh1_rock_breaking_02 ×0.835 @32ms · bfh1_rock_falling_08 ×0.949 @120ms |
| W15_Finisher_03 | bfh1_hit_10 ×0.555 @4ms · explosion ×0.688 @5ms · bfh1_metal_hit_02 ×0.983 @4ms · bfh1_rock_breaking_03 ×0.894 @34ms · bfh1_rock_falling_02 ×0.968 @120ms |
| W15_Sweep_01 | swosh-01 ×0.524 @5ms · swosh-03 ×0.969 @33ms · bfh1_metal_hit_05 ×0.630 @5ms |
| W15_Sweep_02 | swosh-04 ×0.505 @4ms · swosh-06 ×0.957 @33ms · bfh1_metal_hit_01 ×0.624 @6ms |
| W15_Sweep_03 | swosh-07 ×0.506 @5ms · swosh-02 ×0.976 @34ms · bfh1_metal_hit_02 ×0.588 @5ms |
| W15_Ridge_01 | bfh1_rock_breaking_01 ×0.881 @5ms · bfh1_hit_06 ×0.649 @5ms · bfh1_rock_falling_08 ×1.274 @58ms |
| W15_Ridge_02 | bfh1_rock_breaking_02 ×0.846 @6ms · bfh1_hit_10 ×0.692 @4ms · bfh1_rock_falling_02 ×1.263 @59ms |
| W15_Ridge_03 | bfh1_rock_breaking_03 ×0.911 @4ms · bfh1_hit_01 ×0.628 @5ms · bfh1_rock_falling_06 ×1.195 @60ms |
| W15_Pole_01 | bfh1_metal_hit_01 ×0.507 @4ms · hit_03 ×0.577 @6ms · lowFrequency_explosion_000 ×0.821 @6ms |
| W15_Pole_02 | bfh1_metal_hit_02 ×0.501 @5ms · hit_04 ×0.582 @5ms · explosion ×0.817 @5ms |
| W15_PoleWind_01 | sfx100v2_air_01 ×0.498 @5ms · cloth3 ×0.523 @205ms |
| W15_PoleWind_02 | sfx100v2_air_02 ×0.469 @4ms · cloth4 ×0.482 @205ms |
| W15_Landing_01 | bfh1_rock_breaking_01 ×0.659 @6ms · hit_03 ×0.547 @5ms · bfh1_rock_falling_08 ×0.827 @101ms · explosion ×0.648 @23ms · lowFrequency_explosion_000 ×0.508 @158ms |
| W15_Landing_02 | bfh1_rock_breaking_02 ×0.668 @5ms · hit_04 ×0.522 @6ms · bfh1_rock_falling_02 ×0.798 @99ms · lowFrequency_explosion_000 ×0.674 @24ms · explosion ×0.457 @157ms |
| W15_Landing_03 | bfh1_rock_breaking_03 ×0.635 @5ms · hit_01 ×0.534 @5ms · bfh1_rock_falling_06 ×0.810 @100ms · explosion ×0.665 @24ms · lowFrequency_explosion_000 ×0.481 @158ms |
| W15_Gather_01 | swosh-02 ×0.753 @6ms · swosh-04 ×0.735 @56ms |
| W15_Gather_02 | swosh-03 ×0.724 @6ms · swosh-07 ×0.757 @54ms |
| W15_Pillar_01 | bfh1_metal_hit_01 ×0.452 @5ms · explosion ×0.530 @4ms · bfh1_rock_breaking_03 ×0.550 @5ms · explosionCrunch_000 ×0.586 @4ms · bfh1_rock_falling_06 ×0.730 @100ms · bfh1_rock_breaking_03 ×0.723 @249ms · sfx100v2_stones_01 ×0.801 @519ms · bfh1_rock_falling_06 ×0.750 @839ms · gong_01 ×0.684 @24ms |
| W15_Pillar_02 | bfh1_metal_hit_02 ×0.449 @5ms · lowFrequency_explosion_000 ×0.573 @5ms · bfh1_rock_breaking_01 ×0.542 @5ms · explosionCrunch_002 ×0.549 @6ms · bfh1_rock_falling_08 ×0.723 @101ms · bfh1_rock_breaking_01 ×0.689 @249ms · sfx100v2_stones_02 ×0.760 @520ms · bfh1_rock_falling_08 ×0.754 @841ms · gong_02 ×0.727 @24ms |
| W15_Spear_01 | swosh-01 ×1.582 @5ms · bfh1_glass_hit_02 ×1.623 @5ms · knifeSlice ×1.435 @5ms |
| W15_Spear_02 | swosh-04 ×1.497 @5ms · sfx100v2_glass_01 ×1.564 @5ms · knifeSlice2 ×1.304 @6ms |
| W15_Spear_03 | swosh-07 ×1.538 @5ms · bfh1_glass_hit_01 ×1.517 @6ms · knifeSlice ×1.306 @5ms |
| W15_Orb_01 | forceField_001 ×1.452 @6ms · bfh1_wood_hit_02 ×1.740 @5ms · sfx100v2_glass_01 ×1.337 @5ms · swosh-01 ×1.309 @4ms |
| W15_Orb_02 | forceField_002 ×1.470 @6ms · bfh1_wood_hit_03 ×1.678 @6ms · bfh1_glass_hit_01 ×1.394 @5ms · swosh-04 ×1.231 @4ms |
| W15_Orb_03 | forceField_004 ×1.444 @4ms · bfh1_wood_hit_01 ×1.770 @5ms · bfh1_glass_hit_02 ×1.380 @5ms · swosh-07 ×1.232 @6ms |
| W15_Blade_01 | knifeSlice ×1.393 @5ms · swosh-04 ×1.351 @5ms |
| W15_Blade_02 | knifeSlice2 ×1.365 @4ms · swosh-07 ×1.297 @5ms |
| W15_Blade_03 | knifeSlice ×1.261 @5ms · swosh-01 ×1.293 @5ms |
| W15_TwinBlade_01 | knifeSlice ×1.108 @5ms · swosh-04 ×1.072 @5ms · drawKnife3 ×1.376 @80ms · swosh-01 ×1.244 @115ms |
| W15_TwinBlade_02 | knifeSlice2 ×1.136 @5ms · swosh-07 ×1.080 @5ms · drawKnife1 ×1.314 @81ms · swosh-04 ×1.353 @115ms |
| W15_TwinBlade_03 | knifeSlice ×1.134 @6ms · swosh-01 ×1.082 @5ms · drawKnife2 ×1.395 @81ms · swosh-07 ×1.366 @115ms |
| W15_Warp_01 | swosh-02 ×1.167 @5ms · bell_02 ×1.382 @68ms · sfx100v2_glass_01 ×1.033 @4ms |
| W15_Warp_02 | swosh-03 ×1.151 @5ms · bell_03 ×1.378 @67ms · bfh1_glass_hit_01 ×1.043 @4ms |
| W15_ToMelee_01 | drawKnife1 ×1.279 @5ms · bfh1_glass_hit_02 ×1.244 @43ms |
| W15_ToMelee_02 | drawKnife2 ×1.238 @6ms · sfx100v2_glass_01 ×1.275 @43ms |
| W15_ToStaff_01 | bfh1_glass_hit_01 ×0.923 @4ms · bell_02 ×1.388 @45ms |
| W15_ToStaff_02 | bfh1_glass_hit_02 ×0.964 @5ms · bell_03 ×1.385 @44ms |
| W15_Anchor_01 | bell_01 ×1.251 @5ms · bfh1_glass_breaking_03 ×1.173 @35ms |
| W15_Anchor_02 | bell_02 ×1.304 @4ms · bfh1_glass_breaking_05 ×1.157 @36ms |
| W15_Domain_01 | forceField_001 ×0.756 @4ms · bfh1_glass_hit_02 ×0.652 @4ms · bell_03 ×0.903 @75ms · swosh-02 ×0.687 @6ms |
| W15_Domain_02 | forceField_002 ×0.757 @4ms · sfx100v2_glass_01 ×0.620 @5ms · bell_01 ×0.997 @74ms · swosh-03 ×0.717 @5ms |
| W15_Stardust_01 | sfx100v2_air_01 ×0.644 @6ms · sfx100v2_stones_02 ×0.610 @6ms · bell_03 ×1.319 @359ms · bfh1_glass_hit_01 ×1.125 @754ms |
| W15_Stardust_02 | sfx100v2_air_02 ×0.665 @5ms · sfx100v2_stones_03 ×0.604 @6ms · bell_01 ×1.235 @360ms · bfh1_glass_hit_02 ×1.069 @755ms |
| W15_Rewind_01 | swosh-02 ×1.166 @5ms · forceField_002 ×1.359 @5ms · sfx100v2_glass_01 ×1.616 @173ms |
| W15_Rewind_02 | swosh-03 ×1.108 @5ms · forceField_004 ×1.309 @4ms · bfh1_glass_hit_01 ×1.629 @174ms |
| W15_Pulse_01 | laserSmall_000 ×1.039 @4ms · metalClick ×1.356 @5ms · swosh-07 ×1.347 @5ms |
| W15_Pulse_02 | laserSmall_002 ×1.030 @5ms · metalClick ×1.226 @5ms · swosh-01 ×1.327 @5ms |
| W15_Pulse_03 | laserSmall_003 ×1.050 @4ms · metalClick ×1.259 @4ms · swosh-04 ×1.282 @6ms |
| W15_Drone_01 | thrusterFire_001 ×1.119 @5ms · engineCircular_002 ×1.140 @5ms · metalLatch ×1.161 @5ms |
| W15_Drone_02 | thrusterFire_002 ×1.102 @6ms · engineCircular_004 ×1.146 @4ms · metalLatch ×1.090 @5ms |
| W15_Rotor_01 | engineCircular_000 ×0.951 @6ms · sfx100v2_air_02 ×0.819 @5ms |
| W15_Rotor_02 | engineCircular_002 ×0.986 @6ms · sfx100v2_air_03 ×0.849 @5ms |
| W15_Split_01 | metalLatch ×1.057 @5ms · metalClick ×1.196 @52ms · thrusterFire_004 ×1.185 @67ms |
| W15_Split_02 | metalLatch ×1.103 @5ms · metalClick ×1.214 @51ms · thrusterFire_001 ×1.194 @66ms |
| W15_Merge_01 | forceField_001 ×0.904 @5ms · metalLatch ×0.855 @6ms · engineCircular_004 ×1.430 @6ms |
| W15_Merge_02 | forceField_002 ×0.866 @4ms · metalLatch ×0.901 @4ms · engineCircular_000 ×1.425 @5ms |
| W15_Drop_01 | swosh-01 ×0.803 @5ms · thrusterFire_002 ×1.381 @6ms |
| W15_Drop_02 | swosh-04 ×0.784 @5ms · thrusterFire_004 ×1.384 @4ms |
| W15_Deploy_01 | bfh1_metal_hit_01 ×0.832 @4ms · bfh1_hit_06 ×0.653 @4ms · metalLatch ×1.075 @88ms · engineCircular_000 ×1.587 @114ms · metalClick ×1.163 @161ms |
| W15_Deploy_02 | bfh1_metal_hit_02 ×0.874 @5ms · bfh1_hit_10 ×0.650 @5ms · metalLatch ×1.059 @88ms · engineCircular_002 ×1.528 @112ms · metalClick ×1.128 @162ms |
| W15_Deploy_03 | bfh1_metal_hit_05 ×0.800 @5ms · bfh1_hit_01 ×0.625 @5ms · metalLatch ×1.132 @87ms · engineCircular_004 ×1.675 @114ms · metalClick ×1.153 @162ms |
| W15_Lock_01 | laserLarge_000 ×1.295 @5ms · metalLatch ×1.205 @5ms · impactMetal_004 ×1.423 @5ms |
| W15_Lock_02 | laserLarge_001 ×1.348 @5ms · metalLatch ×1.258 @5ms · impactMetal_002 ×1.499 @5ms |
| W15_Shock_01 | impactMetal_002 ×1.226 @5ms · bfh1_metal_hit_02 ×1.323 @4ms · laserSmall_003 ×1.241 @4ms |
| W15_Shock_02 | impactMetal_003 ×1.208 @5ms · bfh1_metal_hit_05 ×1.476 @4ms · laserSmall_000 ×1.257 @6ms |
| W15_Charge_01 | engineCircular_000 ×1.092 @5ms · forceField_002 ×1.138 @5ms · metalClick ×1.456 @5ms · metalClick ×1.500 @387ms · metalClick ×1.546 @724ms |
| W15_Charge_02 | engineCircular_002 ×1.137 @4ms · forceField_004 ×1.108 @5ms · metalClick ×1.522 @5ms · metalClick ×1.498 @386ms · metalClick ×1.420 @724ms |
| W15_Implode_01 | explosionCrunch_000 ×0.874 @5ms · explosion ×0.760 @4ms · impactMetal_004 ×0.827 @4ms · bfh1_metal_hit_01 ×0.668 @6ms · forceField_002 ×0.856 @110ms |
| W15_Implode_02 | explosionCrunch_002 ×0.910 @5ms · lowFrequency_explosion_000 ×0.763 @5ms · impactMetal_002 ×0.838 @4ms · bfh1_metal_hit_02 ×0.630 @5ms · forceField_004 ×0.771 @110ms |
| W15_StaffHit_01 | hit_01 ×0.732 @6ms · bfh1_hit_06 ×0.671 @6ms · bfh1_metal_hit_05 ×0.777 @5ms |
| W15_StaffHit_02 | hit_03 ×0.759 @5ms · bfh1_hit_10 ×0.653 @5ms · bfh1_metal_hit_01 ×0.729 @5ms |
| W15_StaffHit_03 | hit_04 ×0.723 @5ms · bfh1_hit_01 ×0.689 @5ms · bfh1_metal_hit_02 ×0.751 @5ms |
| W15_Critical_01 | bfh1_metal_hit_01 ×1.289 @5ms · bfh1_hit_06 ×0.625 @6ms · lowFrequency_explosion_000 ×0.715 @5ms · bfh1_rock_falling_02 ×1.554 @6ms |
| W15_Critical_02 | bfh1_metal_hit_02 ×1.204 @5ms · bfh1_hit_10 ×0.599 @4ms · explosion ×0.740 @4ms · bfh1_rock_falling_06 ×1.498 @5ms |
| W15_Critical_03 | bfh1_metal_hit_05 ×1.242 @5ms · bfh1_hit_01 ×0.621 @6ms · lowFrequency_explosion_000 ×0.756 @5ms · bfh1_rock_falling_08 ×1.411 @5ms |
| W15_StoneHit_01 | bfh1_rock_breaking_01 ×1.335 @6ms · bfh1_hit_06 ×0.774 @5ms |
| W15_StoneHit_02 | bfh1_rock_breaking_02 ×1.365 @4ms · bfh1_hit_10 ×0.758 @5ms |
| W15_StoneHit_03 | bfh1_rock_breaking_03 ×1.305 @4ms · bfh1_hit_01 ×0.705 @5ms |
| W15_SpearHit_01 | bfh1_glass_hit_01 ×1.295 @5ms · bfh1_glass_breaking_03 ×1.721 @4ms · chop ×1.435 @5ms |
| W15_SpearHit_02 | bfh1_glass_hit_02 ×1.303 @4ms · bfh1_glass_breaking_05 ×1.663 @4ms · chop ×1.333 @4ms |
| W15_SpearHit_03 | sfx100v2_glass_01 ×1.228 @5ms · bfh1_glass_breaking_06 ×1.760 @5ms · chop ×1.419 @5ms |
| W15_SpearHit_04 | bfh1_glass_hit_01 ×1.335 @6ms · bfh1_glass_breaking_01 ×1.728 @5ms · chop ×1.350 @6ms |
| W15_EchoHit_01 | bell_01 ×1.679 @6ms · bfh1_glass_hit_02 ×1.459 @4ms · bfh1_wood_hit_03 ×1.266 @6ms |
| W15_EchoHit_02 | bell_02 ×1.671 @6ms · sfx100v2_glass_01 ×1.410 @5ms · bfh1_wood_hit_01 ×1.413 @6ms |
| W15_EchoHit_03 | bell_03 ×1.593 @5ms · bfh1_glass_hit_01 ×1.527 @5ms · bfh1_wood_hit_02 ×1.375 @6ms |
| W15_OrbHit_01 | bfh1_glass_hit_01 ×1.081 @6ms · bfh1_hit_06 ×1.568 @4ms |
| W15_OrbHit_02 | bfh1_glass_hit_02 ×1.085 @4ms · bfh1_hit_10 ×1.519 @5ms |
| W15_OrbHit_03 | sfx100v2_glass_01 ×1.133 @5ms · bfh1_hit_01 ×1.454 @5ms |
| W15_BladeHit_01 | chop ×1.334 @4ms · knifeSlice2 ×1.462 @4ms · bfh1_hit_10 ×1.160 @6ms |
| W15_BladeHit_02 | chop ×1.342 @6ms · knifeSlice ×1.443 @4ms · bfh1_hit_01 ×1.084 @6ms |
| W15_BladeHit_03 | chop ×1.245 @5ms · knifeSlice2 ×1.611 @6ms · bfh1_hit_06 ×1.186 @5ms |
| W15_PulseHit_01 | impactMetal_002 ×1.427 @5ms · metalClick ×1.526 @6ms · bfh1_hit_10 ×1.354 @5ms |
| W15_PulseHit_02 | impactMetal_003 ×1.533 @5ms · metalClick ×1.499 @5ms · bfh1_hit_01 ×1.300 @6ms |
| W15_PulseHit_03 | impactMetal_004 ×1.543 @5ms · metalClick ×1.514 @5ms · bfh1_hit_06 ×1.277 @5ms |
| W15_LaserHit_01 | laserLarge_000 ×1.651 @5ms · impactMetal_003 ×1.531 @5ms · bfh1_metal_hit_05 ×1.539 @6ms |
| W15_LaserHit_02 | laserLarge_001 ×1.468 @6ms · impactMetal_004 ×1.511 @5ms · bfh1_metal_hit_01 ×1.641 @6ms |
| W15_LaserHit_03 | laserLarge_003 ×1.609 @5ms · impactMetal_002 ×1.542 @6ms · bfh1_metal_hit_02 ×1.627 @5ms |
| W15_MagneticHit_01 | forceField_001 ×1.130 @4ms · impactMetal_003 ×1.085 @5ms · bfh1_metal_hit_05 ×1.025 @4ms · bfh1_hit_01 ×0.884 @6ms |
| W15_MagneticHit_02 | forceField_002 ×1.246 @5ms · impactMetal_004 ×1.077 @5ms · bfh1_metal_hit_01 ×1.003 @5ms · bfh1_hit_06 ×0.991 @4ms |
| W15_MagneticHit_03 | forceField_004 ×1.146 @6ms · impactMetal_002 ×1.084 @6ms · bfh1_metal_hit_02 ×0.950 @5ms · bfh1_hit_10 ×0.954 @5ms |
| W15_Fall_01 | hit_01 ×0.657 @4ms · cloth3 ×0.864 @29ms · bfh1_metal_hit_05 ×0.657 @120ms |
| W15_Fall_02 | hit_03 ×0.667 @4ms · cloth4 ×0.854 @29ms · bfh1_metal_hit_01 ×0.657 @120ms |
| W15_TurretLockAlert_01 | bfh1_glass_hit_01 ×0.901 @4ms · bfh1_wood_hit_02 ×1.399 @6ms · sfx100v2_glass_01 ×1.052 @163ms · bfh1_wood_hit_01 ×1.547 @163ms |
| W15_TurretLockAlert_02 | bfh1_glass_hit_02 ×0.837 @5ms · bfh1_wood_hit_03 ×1.384 @5ms · bfh1_glass_hit_01 ×1.145 @164ms · bfh1_wood_hit_02 ×1.641 @164ms |
| W15_Cannon_01 | laserLarge_000 ×0.738 @5ms · explosionCrunch_002 ×1.076 @5ms · bfh1_metal_hit_05 ×0.648 @6ms |
| W15_Cannon_02 | laserLarge_001 ×0.679 @5ms · explosionCrunch_003 ×1.054 @5ms · bfh1_metal_hit_01 ×0.715 @5ms |
| W15_Cannon_03 | laserLarge_003 ×0.677 @5ms · explosionCrunch_000 ×1.100 @5ms · bfh1_metal_hit_02 ×0.717 @5ms |
| W15_NexusCannon_01 | forceField_001 ×0.837 @4ms · explosionCrunch_002 ×0.796 @5ms · bfh1_metal_hit_05 ×0.558 @4ms |
| W15_NexusCannon_02 | forceField_002 ×0.873 @5ms · explosionCrunch_003 ×0.719 @6ms · bfh1_metal_hit_01 ×0.532 @6ms |
| W15_NexusCannon_03 | forceField_004 ×0.889 @5ms · explosionCrunch_000 ×0.749 @4ms · bfh1_metal_hit_02 ×0.538 @6ms |
| W15_CannonHit_01 | impactMetal_002 ×0.734 @5ms · bfh1_hit_06 ×0.747 @6ms |
| W15_CannonHit_02 | impactMetal_003 ×0.767 @5ms · bfh1_hit_10 ×0.767 @5ms |
| W15_CannonHit_03 | impactMetal_004 ×0.770 @5ms · bfh1_hit_01 ×0.758 @5ms |
| W15_StructureHit_01 | bfh1_rock_breaking_01 ×0.628 @6ms · bfh1_metal_hit_02 ×0.559 @5ms · bfh1_hit_10 ×0.743 @6ms |
| W15_StructureHit_02 | bfh1_rock_breaking_02 ×0.617 @5ms · bfh1_metal_hit_05 ×0.548 @5ms · bfh1_hit_01 ×0.726 @5ms |
| W15_StructureHit_03 | bfh1_rock_breaking_03 ×0.586 @6ms · bfh1_metal_hit_01 ×0.549 @5ms · bfh1_hit_06 ×0.702 @6ms |
| W15_Collapse_01 | bfh1_rock_breaking_01 ×0.539 @5ms · explosionCrunch_002 ×0.716 @5ms · bfh1_rock_falling_08 ×0.639 @184ms · bfh1_rock_breaking_01 ×0.729 @464ms · sfx100v2_stones_02 ×0.773 @682ms |
| W15_Collapse_02 | bfh1_rock_breaking_02 ×0.500 @5ms · explosionCrunch_003 ×0.734 @5ms · bfh1_rock_falling_02 ×0.645 @184ms · bfh1_rock_breaking_02 ×0.717 @464ms · sfx100v2_stones_03 ×0.760 @682ms |
| W15_MechHit_01 | metalClick ×1.221 @5ms · hit_03 ×1.201 @5ms |
| W15_MechHit_02 | metalClick ×1.298 @5ms · hit_04 ×1.204 @5ms |
| W15_MechHit_03 | metalClick ×1.352 @4ms · hit_01 ×1.270 @6ms |
| W15_MechBurst_01 | explosionCrunch_000 ×1.515 @4ms · metalLatch ×1.486 @4ms |
| W15_MechBurst_02 | explosionCrunch_002 ×1.459 @5ms · metalLatch ×1.450 @6ms |
| W15_MechBurst_03 | explosionCrunch_003 ×1.478 @4ms · metalLatch ×1.401 @5ms |
| W15_SwarmStone_01 | bfh1_rock_breaking_01 ×1.255 @5ms · bfh1_metal_hit_02 ×1.239 @5ms |
| W15_SwarmStone_02 | bfh1_rock_breaking_02 ×1.314 @6ms · bfh1_metal_hit_05 ×1.252 @6ms |
| W15_SwarmStone_03 | bfh1_rock_breaking_03 ×1.359 @4ms · bfh1_metal_hit_01 ×1.202 @5ms |
| W15_MinionBlade_01 | swosh-01 ×1.388 @4ms · knifeSlice2 ×1.172 @5ms |
| W15_MinionBlade_02 | swosh-04 ×1.305 @4ms · knifeSlice ×1.147 @5ms |
| W15_MinionBlade_03 | swosh-07 ×1.437 @4ms · knifeSlice2 ×1.138 @5ms |
| W15_MinionShot_01 | swosh-01 ×1.602 @6ms · bfh1_wood_hit_02 ×1.454 @5ms |
| W15_MinionShot_02 | swosh-04 ×1.636 @5ms · bfh1_wood_hit_03 ×1.473 @5ms |
| W15_MinionShot_03 | swosh-07 ×1.469 @6ms · bfh1_wood_hit_01 ×1.351 @5ms |
| W15_MinionHit_01 | bfh1_hit_01 ×1.319 @4ms · bfh1_wood_hit_02 ×1.175 @5ms |
| W15_MinionHit_02 | bfh1_hit_06 ×1.275 @6ms · bfh1_wood_hit_03 ×1.077 @4ms |
| W15_MinionHit_03 | bfh1_hit_10 ×1.208 @5ms · bfh1_wood_hit_01 ×1.200 @5ms |
| W15_Crab_01 | bfh1_wood_hit_01 ×0.954 @4ms · metalLatch ×0.812 @4ms |
| W15_Crab_02 | bfh1_wood_hit_02 ×1.007 @4ms · metalLatch ×0.853 @6ms |
| W15_Crab_03 | bfh1_wood_hit_03 ×0.954 @5ms · metalLatch ×0.906 @4ms |
| W15_BushRustle_01 | rustle02 ×1.007 @5ms · cloth3 ×1.105 @6ms |
| W15_BushRustle_02 | rustle06 ×1.101 @6ms · cloth4 ×1.092 @4ms |
| W15_BushRustle_03 | rustle09 ×1.041 @5ms · cloth1 ×1.214 @5ms |
| W15_Select_01 | bfh1_glass_hit_01 ×1.208 @6ms · bfh1_wood_hit_02 ×1.654 @4ms |
| W15_Select_02 | bfh1_glass_hit_02 ×1.290 @4ms · bfh1_wood_hit_03 ×1.634 @6ms |
| W15_Select_03 | sfx100v2_glass_01 ×1.271 @5ms · bfh1_wood_hit_01 ×1.516 @6ms |
| W15_Confirm_01 | gong_01 ×0.994 @4ms · bfh1_metal_hit_02 ×0.677 @6ms · bell_03 ×1.025 @4ms |
| W15_Confirm_02 | gong_02 ×0.982 @4ms · bfh1_metal_hit_05 ×0.692 @4ms · bell_01 ×1.007 @4ms |
| W15_Shop_01 | handleCoins ×1.113 @4ms · bfh1_glass_hit_02 ×1.645 @31ms |
| W15_Shop_02 | handleCoins2 ×1.117 @4ms · sfx100v2_glass_01 ×1.578 @31ms |
| W15_Shop_03 | handleCoins ×1.037 @5ms · bfh1_glass_hit_01 ×1.749 @32ms |
| W15_Level_01 | bfh1_glass_hit_01 ×1.103 @6ms · bell_02 ×1.329 @79ms · bell_03 ×1.562 @142ms |
| W15_Level_02 | bfh1_glass_hit_02 ×1.135 @5ms · bell_03 ×1.264 @79ms · bell_01 ×1.704 @143ms |
| W15_Cooldown_01 | bfh1_wood_hit_01 ×0.798 @5ms · bfh1_hit_06 ×1.164 @5ms |
| W15_Cooldown_02 | bfh1_wood_hit_02 ×0.785 @4ms · bfh1_hit_10 ×1.182 @5ms |
| W15_LowMana_01 | bfh1_wood_hit_01 ×0.715 @4ms · bfh1_glass_hit_02 ×0.789 @43ms |
| W15_LowMana_02 | bfh1_wood_hit_02 ×0.703 @4ms · sfx100v2_glass_01 ×0.823 @43ms |
| W15_Recall_01 | forceField_001 ×0.647 @4ms · swosh-03 ×0.528 @6ms · bell_03 ×0.948 @290ms |
| W15_Recall_02 | forceField_002 ×0.618 @5ms · swosh-06 ×0.557 @4ms · bell_01 ×0.931 @290ms |
| W15_Revive_01 | gong_01 ×1.224 @5ms · bfh1_glass_hit_02 ×1.393 @115ms |
| W15_Revive_02 | gong_02 ×1.232 @5ms · sfx100v2_glass_01 ×1.312 @114ms |
| W15_Kill_01 | bfh1_metal_hit_01 ×0.798 @6ms · gong_02 ×1.031 @4ms · bfh1_hit_10 ×0.574 @5ms |
| W15_Kill_02 | bfh1_metal_hit_02 ×0.749 @5ms · gong_01 ×1.080 @5ms · bfh1_hit_01 ×0.537 @4ms |
| W15_FirstBlood_01 | gong_01 ×0.744 @5ms · bfh1_metal_hit_02 ×0.835 @5ms · bell_03 ×1.171 @121ms |
| W15_FirstBlood_02 | gong_02 ×0.721 @5ms · bfh1_metal_hit_05 ×0.818 @4ms · bell_01 ×1.073 @119ms |
| W15_Objective_01 | gong_01 ×0.731 @5ms · bfh1_rock_breaking_02 ×0.722 @6ms · bell_03 ×0.905 @6ms |
| W15_Objective_02 | gong_02 ×0.795 @5ms · bfh1_rock_breaking_03 ×0.799 @4ms · bell_01 ×0.901 @5ms |
| W15_Victory_01 | gong_01 ×0.877 @5ms · bfh1_metal_hit_02 ×0.718 @6ms · bell_03 ×1.100 @168ms · bfh1_glass_hit_01 ×1.463 @219ms |
| W15_Victory_02 | gong_02 ×0.866 @5ms · bfh1_metal_hit_05 ×0.713 @5ms · bell_01 ×1.125 @166ms · bfh1_glass_hit_02 ×1.490 @220ms |
| W15_Defeat_01 | gong_01 ×0.562 @5ms · bfh1_hit_06 ×0.609 @4ms · bell_03 ×0.698 @196ms |
| W15_Defeat_02 | gong_02 ×0.589 @5ms · bfh1_hit_10 ×0.552 @5ms · bell_01 ×0.752 @194ms |

## 原音索引

| 文件名 | 原包 | 包内路径 |
|---|---|---|
| bell_01 | 100-cc0-sfx.zip | bell_01.ogg |
| bell_02 | 100-cc0-sfx.zip | bell_02.ogg |
| bell_03 | 100-cc0-sfx.zip | bell_03.ogg |
| bfh1_glass_breaking_01 | 75-cc0-breaking-falling-hit-sfx.zip | bfh1_glass_breaking_01.ogg |
| bfh1_glass_breaking_03 | 75-cc0-breaking-falling-hit-sfx.zip | bfh1_glass_breaking_03.ogg |
| bfh1_glass_breaking_05 | 75-cc0-breaking-falling-hit-sfx.zip | bfh1_glass_breaking_05.ogg |
| bfh1_glass_breaking_06 | 75-cc0-breaking-falling-hit-sfx.zip | bfh1_glass_breaking_06.ogg |
| bfh1_glass_hit_01 | 75-cc0-breaking-falling-hit-sfx.zip | bfh1_glass_hit_01.ogg |
| bfh1_glass_hit_02 | 75-cc0-breaking-falling-hit-sfx.zip | bfh1_glass_hit_02.ogg |
| bfh1_hit_01 | 75-cc0-breaking-falling-hit-sfx.zip | bfh1_hit_01.ogg |
| bfh1_hit_06 | 75-cc0-breaking-falling-hit-sfx.zip | bfh1_hit_06.ogg |
| bfh1_hit_10 | 75-cc0-breaking-falling-hit-sfx.zip | bfh1_hit_10.ogg |
| bfh1_metal_hit_01 | 75-cc0-breaking-falling-hit-sfx.zip | bfh1_metal_hit_01.ogg |
| bfh1_metal_hit_02 | 75-cc0-breaking-falling-hit-sfx.zip | bfh1_metal_hit_02.ogg |
| bfh1_metal_hit_05 | 75-cc0-breaking-falling-hit-sfx.zip | bfh1_metal_hit_05.ogg |
| bfh1_rock_breaking_01 | 75-cc0-breaking-falling-hit-sfx.zip | bfh1_rock_breaking_01.ogg |
| bfh1_rock_breaking_02 | 75-cc0-breaking-falling-hit-sfx.zip | bfh1_rock_breaking_02.ogg |
| bfh1_rock_breaking_03 | 75-cc0-breaking-falling-hit-sfx.zip | bfh1_rock_breaking_03.ogg |
| bfh1_rock_falling_02 | 75-cc0-breaking-falling-hit-sfx.zip | bfh1_rock_falling_02.ogg |
| bfh1_rock_falling_06 | 75-cc0-breaking-falling-hit-sfx.zip | bfh1_rock_falling_06.ogg |
| bfh1_rock_falling_08 | 75-cc0-breaking-falling-hit-sfx.zip | bfh1_rock_falling_08.ogg |
| bfh1_wood_hit_01 | 75-cc0-breaking-falling-hit-sfx.zip | bfh1_wood_hit_01.ogg |
| bfh1_wood_hit_02 | 75-cc0-breaking-falling-hit-sfx.zip | bfh1_wood_hit_02.ogg |
| bfh1_wood_hit_03 | 75-cc0-breaking-falling-hit-sfx.zip | bfh1_wood_hit_03.ogg |
| chop | 50-rpg-sound-effects.zip | OGG/chop.ogg |
| cloth1 | 50-rpg-sound-effects.zip | OGG/cloth1.ogg |
| cloth3 | 50-rpg-sound-effects.zip | OGG/cloth3.ogg |
| cloth4 | 50-rpg-sound-effects.zip | OGG/cloth4.ogg |
| drawKnife1 | 50-rpg-sound-effects.zip | OGG/drawKnife1.ogg |
| drawKnife2 | 50-rpg-sound-effects.zip | OGG/drawKnife2.ogg |
| drawKnife3 | 50-rpg-sound-effects.zip | OGG/drawKnife3.ogg |
| engineCircular_000 | sci-fi-sounds.zip | Audio/engineCircular_000.ogg |
| engineCircular_002 | sci-fi-sounds.zip | Audio/engineCircular_002.ogg |
| engineCircular_004 | sci-fi-sounds.zip | Audio/engineCircular_004.ogg |
| explosion | 100-cc0-sfx.zip | explosion.ogg |
| explosionCrunch_000 | sci-fi-sounds.zip | Audio/explosionCrunch_000.ogg |
| explosionCrunch_002 | sci-fi-sounds.zip | Audio/explosionCrunch_002.ogg |
| explosionCrunch_003 | sci-fi-sounds.zip | Audio/explosionCrunch_003.ogg |
| forceField_001 | sci-fi-sounds.zip | Audio/forceField_001.ogg |
| forceField_002 | sci-fi-sounds.zip | Audio/forceField_002.ogg |
| forceField_004 | sci-fi-sounds.zip | Audio/forceField_004.ogg |
| gong_01 | 100-cc0-sfx.zip | gong_01.ogg |
| gong_02 | 100-cc0-sfx.zip | gong_02.ogg |
| handleCoins | 50-rpg-sound-effects.zip | OGG/handleCoins.ogg |
| handleCoins2 | 50-rpg-sound-effects.zip | OGG/handleCoins2.ogg |
| hit_01 | 100-cc0-sfx.zip | hit_01.ogg |
| hit_03 | 100-cc0-sfx.zip | hit_03.ogg |
| hit_04 | 100-cc0-sfx.zip | hit_04.ogg |
| impactMetal_002 | sci-fi-sounds.zip | Audio/impactMetal_002.ogg |
| impactMetal_003 | sci-fi-sounds.zip | Audio/impactMetal_003.ogg |
| impactMetal_004 | sci-fi-sounds.zip | Audio/impactMetal_004.ogg |
| knifeSlice | 50-rpg-sound-effects.zip | OGG/knifeSlice.ogg |
| knifeSlice2 | 50-rpg-sound-effects.zip | OGG/knifeSlice2.ogg |
| laserLarge_000 | sci-fi-sounds.zip | Audio/laserLarge_000.ogg |
| laserLarge_001 | sci-fi-sounds.zip | Audio/laserLarge_001.ogg |
| laserLarge_003 | sci-fi-sounds.zip | Audio/laserLarge_003.ogg |
| laserSmall_000 | sci-fi-sounds.zip | Audio/laserSmall_000.ogg |
| laserSmall_002 | sci-fi-sounds.zip | Audio/laserSmall_002.ogg |
| laserSmall_003 | sci-fi-sounds.zip | Audio/laserSmall_003.ogg |
| lowFrequency_explosion_000 | sci-fi-sounds.zip | Audio/lowFrequency_explosion_000.ogg |
| metalClick | 50-rpg-sound-effects.zip | OGG/metalClick.ogg |
| metalLatch | 50-rpg-sound-effects.zip | OGG/metalLatch.ogg |
| rustle02 | 20-rustles-dry-leaves.7z | rustle/rustle02.flac |
| rustle06 | 20-rustles-dry-leaves.7z | rustle/rustle06.flac |
| rustle09 | 20-rustles-dry-leaves.7z | rustle/rustle09.flac |
| sfx100v2_air_01 | 100-cc0-sfx-2.zip | sfx100v2_air_01.ogg |
| sfx100v2_air_02 | 100-cc0-sfx-2.zip | sfx100v2_air_02.ogg |
| sfx100v2_air_03 | 100-cc0-sfx-2.zip | sfx100v2_air_03.ogg |
| sfx100v2_glass_01 | 100-cc0-sfx-2.zip | sfx100v2_glass_01.ogg |
| sfx100v2_stones_01 | 100-cc0-sfx-2.zip | sfx100v2_stones_01.ogg |
| sfx100v2_stones_02 | 100-cc0-sfx-2.zip | sfx100v2_stones_02.ogg |
| sfx100v2_stones_03 | 100-cc0-sfx-2.zip | sfx100v2_stones_03.ogg |
| swosh-01 | swish-bamboo-stick-weapon-swhoshes.7z | swosh-01.flac |
| swosh-02 | swish-bamboo-stick-weapon-swhoshes.7z | swosh-02.flac |
| swosh-03 | swish-bamboo-stick-weapon-swhoshes.7z | swosh-03.flac |
| swosh-04 | swish-bamboo-stick-weapon-swhoshes.7z | swosh-04.flac |
| swosh-06 | swish-bamboo-stick-weapon-swhoshes.7z | swosh-06.flac |
| swosh-07 | swish-bamboo-stick-weapon-swhoshes.7z | swosh-07.flac |
| thrusterFire_001 | sci-fi-sounds.zip | Audio/thrusterFire_001.ogg |
| thrusterFire_002 | sci-fi-sounds.zip | Audio/thrusterFire_002.ogg |
| thrusterFire_004 | sci-fi-sounds.zip | Audio/thrusterFire_004.ogg |
