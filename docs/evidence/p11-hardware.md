# Evidência — Fase 11, Task 5: hardware físico observado na sessão real

- Data: 2026-11-30. Sessão do utilizador: `XDG_SESSION_TYPE=wayland`, `WAYLAND_DISPLAY=wayland-1`, KWin 6.8.3.
- Comandos executados **na sessão real**, sem criar saídas virtuais e sem alterar a configuração do ecrã: `kscreen-doctor -o` e `wayland-info`.
- Os ficheiros `docs/evidence/p11-kscreen-doctor-raw.txt` (1 303 bytes, com as sequências de cor ANSI) e `docs/evidence/p11-wayland-info-raw.txt` (442 linhas, 22 953 bytes) guardam a saída bruta integral. Os blocos abaixo reproduzem exactamente o mesmo texto, com apenas as sequências de cor ANSI removidas para legibilidade; nenhuma linha foi acrescentada, suprimida ou reordenada.

## Resultado observado

- **Uma única saída física**: `eDP-1` (identificador `f48497ae-eb34-487f-90cf-8dfc89b38f43`), `enabled`, `connected`, `priority 1`, tipo `Panel` — o ecrã integrado (`Built-in Screen`).
- Modo activo `1920x1080@60.05` (≈ 60 Hz; os restantes 12 modos estão listados no bloco cru), `Geometry: 0,0 1920x1080`, `Scale: 1`, `Rotation: 1`, `Overscan: 0`.
- `wayland-info` confirma um único `xdg_output_v1`: `output: 64`, `name: 'eDP-1'`, `description: 'Built-in Screen'`, `logical_x: 0, logical_y: 0`, `logical_width: 1920, logical_height: 1080`. O `wp_color_manager_v1` também referencia apenas o `output: 64`. Não aparece nenhuma saída `Virtual-*`.
- **Nenhuma saída virtual foi criada nesta task.** As sessões `kwin_wayland --virtual --output-count 2` das Tasks 2 e 4 permanecem classificadas `virtual` e não são usadas para afirmar hardware físico.

## Classificação (quatro graus de ADR-0007 inalterados)

| Verificação | Grau | Limite |
|---|---|---|
| Uma saída física `eDP-1`, `1920x1080@60`, escala 1, observada com `kscreen-doctor -o` e `wayland-info` na sessão real | `actual compositor verification` | Apenas esta saída; não implica suporte multi-saída |
| Dois monitores **físicos** | `unverified` / `blocked` | Só existe um ecrã físico nesta máquina; as saídas `Virtual-0`/`Virtual-1` de fases anteriores são `virtual` |
| Escala mista entre saídas | `unverified` / `blocked` | Uma única saída, escala 1; não há segunda saída para comparar |
| `outputSerial` não vazio | `unverified` / `blocked` | `serialNumber` veio vazio em `listDisplays` na Fase 9 (Task 7) e nos ecrãs virtuais da Fase 10; nada aqui o altera |
| Topologia dinâmica (ligar/desligar ou reordenar ecrãs físicos) | `unverified` / `blocked` | Não foi exercitada; a reordenação anterior ocorreu apenas em KWin virtual |

Nada neste ficheiro é `simulated backend` nem promove evidência `virtual` a `actual compositor verification`.

## Saída bruta — `kscreen-doctor -o`

```text
Output: 1 eDP-1 f48497ae-eb34-487f-90cf-8dfc89b38f43
	enabled
	connected
	priority 1
	Panel
	replication source:0
	Modes:  1:1920x1080@60.05*!  2:1280x1024@59.90  3:1280x1024@59.90  4:1024x768@59.92  5:1024x768@59.92  6:1280x800@59.81  7:1280x800@59.99  8:1600x900@59.95  9:1600x900@59.95  10:1368x768@59.88  11:1368x768@59.88  12:1280x720@59.85  13:1280x720@59.85 
	Custom modes: None
	Geometry: 0,0 1920x1080
	Scale: 1
	Rotation: 1
	Overscan: 0
	Vrr: incapable
	RgbRange: Automatic
	HDR: incapable
	Wide Color Gamut: incapable
	ICC profile: none
	Color profile source: sRGB
	Color power preference: prefer efficiency and performance
	Brightness control: supported, set to 100% and dimming to 100%
	Color resolution: automatic (10), range: [6; 12] bits per color
	Allow EDR: always
	Sharpness control: unsupported
	Automatic brightness: unsupported
	Auto Rotate Policy: incapable
	Adaptive backlight modulation: unsupported
```

## Saída bruta — `wayland-info`

```text
interface: 'wl_compositor',                              version:  6, name:  1
interface: 'zwp_tablet_manager_v2',                      version:  2, name:  3
interface: 'zwp_keyboard_shortcuts_inhibit_manager_v1',  version:  1, name:  4
interface: 'xdg_session_manager_v1',                     version:  1, name:  5
interface: 'zxdg_decoration_manager_v1',                 version:  2, name:  6
interface: 'wp_viewporter',                              version:  1, name:  7
interface: 'wp_security_context_manager_v1',             version:  1, name:  8
interface: 'wp_fractional_scale_manager_v1',             version:  1, name:  9
interface: 'wl_shm',                                     version:  2, name: 10
	formats (fourcc):
	0x34324752 = 'RG24'
	0x34324742 = 'BG24'
	0x48344258 = 'XB4H'
	0x48344241 = 'AB4H'
	0x38344258 = 'XB48'
	0x38344241 = 'AB48'
	0x30334258 = 'XB30'
	0x30334241 = 'AB30'
	0x30335258 = 'XR30'
	0x30335241 = 'AR30'
	0x56555958 = 'XYUV'
	         1 = 'XR24'
	         0 = 'AR24'
interface: 'wl_seat',                                    version: 11, name: 11
	name: seat0
	capabilities: pointer keyboard
	keyboard repeat rate: 25
	keyboard repeat delay: 600
interface: 'zwp_pointer_gestures_v1',                    version:  3, name: 12
interface: 'zwp_pointer_constraints_v1',                 version:  1, name: 13
interface: 'zwp_relative_pointer_manager_v1',            version:  1, name: 14
interface: 'wl_data_device_manager',                     version:  3, name: 15
interface: 'ext_data_control_manager_v1',                version:  1, name: 16
interface: 'wp_cursor_shape_manager_v1',                 version:  2, name: 17
interface: 'zwp_primary_selection_device_manager_v1',    version:  1, name: 18
interface: 'org_kde_kwin_idle',                          version:  1, name: 19
interface: 'zwp_idle_inhibit_manager_v1',                version:  1, name: 20
interface: 'ext_idle_notifier_v1',                       version:  2, name: 21
interface: 'org_kde_plasma_shell',                       version:  8, name: 22
interface: 'org_kde_kwin_appmenu_manager',               version:  2, name: 23
interface: 'org_kde_kwin_server_decoration_palette_manager', version:  1, name: 24
interface: 'org_kde_plasma_window_management',           version: 21, name: 25
interface: 'org_kde_plasma_virtual_desktop_management',  version:  4, name: 26
interface: 'org_kde_plasma_activation_feedback',         version:  1, name: 27
interface: 'org_kde_kwin_shadow_manager',                version:  2, name: 28
interface: 'org_kde_kwin_dpms_manager',                  version:  1, name: 29
interface: 'org_kde_kwin_server_decoration_manager',     version:  1, name: 30
interface: 'kde_output_management_v2',                   version: 22, name: 31
interface: 'kde_output_device_registry_v2',              version: 26, name: 32
interface: 'zxdg_output_manager_v1',                     version:  3, name: 33
	xdg_output_v1
		output: 64
		name: 'eDP-1'
		description: 'Built-in Screen'
		logical_x: 0, logical_y: 0
		logical_width: 1920, logical_height: 1080
interface: 'wl_subcompositor',                           version:  1, name: 34
interface: 'zxdg_exporter_v2',                           version:  1, name: 35
interface: 'zxdg_importer_v2',                           version:  1, name: 36
interface: 'xdg_activation_v1',                          version:  1, name: 39
interface: 'kde_lockscreen_overlay_v1',                  version:  1, name: 40
interface: 'wp_content_type_manager_v1',                 version:  1, name: 41
interface: 'wp_tearing_control_manager_v1',              version:  1, name: 42
interface: 'xdg_toplevel_drag_manager_v1',               version:  1, name: 43
interface: 'xdg_toplevel_icon_manager_v1',               version:  1, name: 44
interface: 'kde_screen_edge_manager_v1',                 version:  1, name: 45
interface: 'wp_presentation',                            version:  2, name: 46
	presentation clock id: 1 (CLOCK_MONOTONIC)
interface: 'wp_color_manager_v1',                        version:  3, name: 47
	supported rendering intents:
		perceptual
		relative
		absolute
		relative_bpc
	supported features:
		parametric
		extended_target_volume
		set_mastering_display_primaries
		set_primaries
		set_luminances
		windows_scrgb
	supported named transfer functions:
		gamma22
		st2084_pq
		ext_linear
		bt1886
		hlg
	supported named primaries:
		srgb
		pal_m
		pal
		ntsc
		generic_film
		bt2020
		cie1931_xyz
		dci_p3
		display_p3
		adobe_rgb
	output: 64
		image description id: 14
		primaries (xy):
			 red: 0.640000 0.330000 green: 0.300000 0.600000
			blue: 0.150000 0.060000 white: 0.312700 0.329000
		primaries_named: srgb
		tf_named: gamma22
		luminances (cd/m²): min 0.0100 max 200 reference 200
		target primaries (xy):
			 red: 0.640000 0.330000 green: 0.300000 0.600000
			blue: 0.150000 0.060000 white: 0.312700 0.329000
		target_luminances (cd/m²): min 0.0100 max 200
		max_cll (cd/m²): 200
		max_fall (cd/m²): 200
interface: 'xdg_wm_dialog_v1',                           version:  1, name: 48
interface: 'kde_external_brightness_v1',                 version:  3, name: 49
interface: 'wp_alpha_modifier_v1',                       version:  1, name: 50
interface: 'wl_fixes',                                   version:  1, name: 51
interface: 'wp_fifo_manager_v1',                         version:  1, name: 52
interface: 'wp_single_pixel_buffer_manager_v1',          version:  1, name: 53
interface: 'xdg_toplevel_tag_manager_v1',                version:  1, name: 54
interface: 'wp_color_representation_manager_v1',         version:  1, name: 55
	supported alpha modes:
		premultiplied alpha in electrical values
	supported matrix coefficients and ranges:
		identity, full range
		bt601, limited range
		bt601, full range
		bt709, limited range
		bt709, full range
		bt2020, limited range
		bt2020, full range
interface: 'wp_pointer_warp_v1',                         version:  1, name: 56
interface: 'ext_background_effect_manager_v1',           version:  1, name: 57
interface: 'org_kde_kwin_fake_input',                    version:  6, name: 58
interface: 'zwp_linux_dmabuf_v1',                        version:  6, name: 59
	main device: 0xE280 (/dev/dri/card1 or /dev/dri/renderD128)
	tranche
		target device: 0xE280 (/dev/dri/card1 or /dev/dri/renderD128)
		flags: none
		formats (fourcc) and modifiers (names):
		0x30313453 = 'S410'; 0x0000000000000000 = LINEAR
		0x30313453 = 'S410'; 0x0100000000000001 = INTEL_X_TILED
		0x30313453 = 'S410'; 0x0100000000000002 = INTEL_Y_TILED
		0x30313453 = 'S410'; 0x00ffffffffffffff = INVALID
		0x48344241 = 'AB4H'; 0x0000000000000000 = LINEAR
		0x48344241 = 'AB4H'; 0x0100000000000001 = INTEL_X_TILED
		0x48344241 = 'AB4H'; 0x0100000000000002 = INTEL_Y_TILED
		0x48344241 = 'AB4H'; 0x0100000000000004 = INTEL_Y_TILED_CCS
		0x48344241 = 'AB4H'; 0x00ffffffffffffff = INVALID
		0x30313053 = 'S010'; 0x0000000000000000 = LINEAR
		0x30313053 = 'S010'; 0x0100000000000001 = INTEL_X_TILED
		0x30313053 = 'S010'; 0x0100000000000002 = INTEL_Y_TILED
		0x30313053 = 'S010'; 0x00ffffffffffffff = INVALID
		0x20203852 = 'R8  '; 0x0000000000000000 = LINEAR
		0x20203852 = 'R8  '; 0x0100000000000001 = INTEL_X_TILED
		0x20203852 = 'R8  '; 0x0100000000000002 = INTEL_Y_TILED
		0x20203852 = 'R8  '; 0x00ffffffffffffff = INVALID
		0x31315559 = 'YU11'; 0x0000000000000000 = LINEAR
		0x31315559 = 'YU11'; 0x0100000000000001 = INTEL_X_TILED
		0x31315559 = 'YU11'; 0x0100000000000002 = INTEL_Y_TILED
		0x31315559 = 'YU11'; 0x00ffffffffffffff = INVALID
		0x32313053 = 'S012'; 0x0000000000000000 = LINEAR
		0x32313053 = 'S012'; 0x0100000000000001 = INTEL_X_TILED
		0x32313053 = 'S012'; 0x0100000000000002 = INTEL_Y_TILED
		0x32313053 = 'S012'; 0x00ffffffffffffff = INVALID
		0x34325659 = 'YV24'; 0x0000000000000000 = LINEAR
		0x34325659 = 'YV24'; 0x0100000000000001 = INTEL_X_TILED
		0x34325659 = 'YV24'; 0x0100000000000002 = INTEL_Y_TILED
		0x34325659 = 'YV24'; 0x00ffffffffffffff = INVALID
		0x46384241 = 'AB8F'; 0x0000000000000000 = LINEAR
		0x46384241 = 'AB8F'; 0x0100000000000001 = INTEL_X_TILED
		0x46384241 = 'AB8F'; 0x0100000000000002 = INTEL_Y_TILED
		0x46384241 = 'AB8F'; 0x0100000000000004 = INTEL_Y_TILED_CCS
		0x46384241 = 'AB8F'; 0x00ffffffffffffff = INVALID
		0x38344258 = 'XB48'; 0x0000000000000000 = LINEAR
		0x38344258 = 'XB48'; 0x0100000000000001 = INTEL_X_TILED
		0x38344258 = 'XB48'; 0x0100000000000002 = INTEL_Y_TILED
		0x38344258 = 'XB48'; 0x0100000000000004 = INTEL_Y_TILED_CCS
		0x38344258 = 'XB48'; 0x00ffffffffffffff = INVALID
		0x36313050 = 'P016'; 0x0000000000000000 = LINEAR
		0x36313050 = 'P016'; 0x0100000000000001 = INTEL_X_TILED
		0x36313050 = 'P016'; 0x0100000000000002 = INTEL_Y_TILED
		0x36313050 = 'P016'; 0x00ffffffffffffff = INVALID
		0x30313459 = 'Y410'; 0x0000000000000000 = LINEAR
		0x30313459 = 'Y410'; 0x0100000000000001 = INTEL_X_TILED
		0x30313459 = 'Y410'; 0x0100000000000002 = INTEL_Y_TILED
		0x30313459 = 'Y410'; 0x00ffffffffffffff = INVALID
		0x36314752 = 'RG16'; 0x0000000000000000 = LINEAR
		0x36314752 = 'RG16'; 0x0100000000000001 = INTEL_X_TILED
		0x36314752 = 'RG16'; 0x0100000000000002 = INTEL_Y_TILED
		0x36314752 = 'RG16'; 0x00ffffffffffffff = INVALID
		0x20363152 = 'R16 '; 0x0000000000000000 = LINEAR
		0x20363152 = 'R16 '; 0x0100000000000001 = INTEL_X_TILED
		0x20363152 = 'R16 '; 0x0100000000000002 = INTEL_Y_TILED
		0x20363152 = 'R16 '; 0x00ffffffffffffff = INVALID
		0x36315559 = 'YU16'; 0x0000000000000000 = LINEAR
		0x36315559 = 'YU16'; 0x0100000000000001 = INTEL_X_TILED
		0x36315559 = 'YU16'; 0x0100000000000002 = INTEL_Y_TILED
		0x36315559 = 'YU16'; 0x00ffffffffffffff = INVALID
		0x48202052 = 'R  H'; 0x0000000000000000 = LINEAR
		0x48202052 = 'R  H'; 0x0100000000000001 = INTEL_X_TILED
		0x48202052 = 'R  H'; 0x0100000000000002 = INTEL_Y_TILED
		0x48202052 = 'R  H'; 0x00ffffffffffffff = INVALID
		0x46202052 = 'R  F'; 0x0000000000000000 = LINEAR
		0x46202052 = 'R  F'; 0x0100000000000001 = INTEL_X_TILED
		0x46202052 = 'R  F'; 0x0100000000000002 = INTEL_Y_TILED
		0x46202052 = 'R  F'; 0x0100000000000004 = INTEL_Y_TILED_CCS
		0x46202052 = 'R  F'; 0x00ffffffffffffff = INVALID
		0x36313253 = 'S216'; 0x0000000000000000 = LINEAR
		0x36313253 = 'S216'; 0x0100000000000001 = INTEL_X_TILED
		0x36313253 = 'S216'; 0x0100000000000002 = INTEL_Y_TILED
		0x36313253 = 'S216'; 0x00ffffffffffffff = INVALID
		0x36313053 = 'S016'; 0x0000000000000000 = LINEAR
		0x36313053 = 'S016'; 0x0100000000000001 = INTEL_X_TILED
		0x36313053 = 'S016'; 0x0100000000000002 = INTEL_Y_TILED
		0x36313053 = 'S016'; 0x00ffffffffffffff = INVALID
		0x35315241 = 'AR15'; 0x0000000000000000 = LINEAR
		0x35315241 = 'AR15'; 0x0100000000000001 = INTEL_X_TILED
		0x35315241 = 'AR15'; 0x0100000000000002 = INTEL_Y_TILED
		0x35315241 = 'AR15'; 0x00ffffffffffffff = INVALID
		0x36313453 = 'S416'; 0x0000000000000000 = LINEAR
		0x36313453 = 'S416'; 0x0100000000000001 = INTEL_X_TILED
		0x36313453 = 'S416'; 0x0100000000000002 = INTEL_Y_TILED
		0x36313453 = 'S416'; 0x00ffffffffffffff = INVALID
		0x46205247 = 'GR F'; 0x0000000000000000 = LINEAR
		0x46205247 = 'GR F'; 0x0100000000000001 = INTEL_X_TILED
		0x46205247 = 'GR F'; 0x0100000000000002 = INTEL_Y_TILED
		0x46205247 = 'GR F'; 0x0100000000000004 = INTEL_Y_TILED_CCS
		0x46205247 = 'GR F'; 0x00ffffffffffffff = INVALID
		0x31315659 = 'YV11'; 0x0000000000000000 = LINEAR
		0x31315659 = 'YV11'; 0x0100000000000001 = INTEL_X_TILED
		0x31315659 = 'YV11'; 0x0100000000000002 = INTEL_Y_TILED
		0x31315659 = 'YV11'; 0x00ffffffffffffff = INVALID
		0x36313459 = 'Y416'; 0x0000000000000000 = LINEAR
		0x36313459 = 'Y416'; 0x0100000000000001 = INTEL_X_TILED
		0x36313459 = 'Y416'; 0x0100000000000002 = INTEL_Y_TILED
		0x36313459 = 'Y416'; 0x00ffffffffffffff = INVALID
		0x36313259 = 'Y216'; 0x0000000000000000 = LINEAR
		0x36313259 = 'Y216'; 0x0100000000000001 = INTEL_X_TILED
		0x36313259 = 'Y216'; 0x0100000000000002 = INTEL_Y_TILED
		0x36313259 = 'Y216'; 0x00ffffffffffffff = INVALID
		0x39565559 = 'YUV9'; 0x0000000000000000 = LINEAR
		0x39565559 = 'YUV9'; 0x0100000000000001 = INTEL_X_TILED
		0x39565559 = 'YUV9'; 0x0100000000000002 = INTEL_Y_TILED
		0x39565559 = 'YUV9'; 0x00ffffffffffffff = INVALID
		0x32315241 = 'AR12'; 0x0000000000000000 = LINEAR
		0x32315241 = 'AR12'; 0x0100000000000001 = INTEL_X_TILED
		0x32315241 = 'AR12'; 0x0100000000000002 = INTEL_Y_TILED
		0x32315241 = 'AR12'; 0x00ffffffffffffff = INVALID
		0x32313253 = 'S212'; 0x0000000000000000 = LINEAR
		0x32313253 = 'S212'; 0x0100000000000001 = INTEL_X_TILED
		0x32313253 = 'S212'; 0x0100000000000002 = INTEL_Y_TILED
		0x32313253 = 'S212'; 0x00ffffffffffffff = INVALID
		0x30313259 = 'Y210'; 0x0000000000000000 = LINEAR
		0x30313259 = 'Y210'; 0x0100000000000001 = INTEL_X_TILED
		0x30313259 = 'Y210'; 0x0100000000000002 = INTEL_Y_TILED
		0x30313259 = 'Y210'; 0x00ffffffffffffff = INVALID
		0x32313459 = 'Y412'; 0x0000000000000000 = LINEAR
		0x32313459 = 'Y412'; 0x0100000000000001 = INTEL_X_TILED
		0x32313459 = 'Y412'; 0x0100000000000002 = INTEL_Y_TILED
		0x32313459 = 'Y412'; 0x00ffffffffffffff = INVALID
		0x32335247 = 'GR32'; 0x0000000000000000 = LINEAR
		0x32335247 = 'GR32'; 0x0100000000000001 = INTEL_X_TILED
		0x32335247 = 'GR32'; 0x0100000000000002 = INTEL_Y_TILED
		0x32335247 = 'GR32'; 0x0100000000000004 = INTEL_Y_TILED_CCS
		0x32335247 = 'GR32'; 0x00ffffffffffffff = INVALID
		0x48205247 = 'GR H'; 0x0000000000000000 = LINEAR
		0x48205247 = 'GR H'; 0x0100000000000001 = INTEL_X_TILED
		0x48205247 = 'GR H'; 0x0100000000000002 = INTEL_Y_TILED
		0x48205247 = 'GR H'; 0x0100000000000004 = INTEL_Y_TILED_CCS
		0x48205247 = 'GR H'; 0x00ffffffffffffff = INVALID
		0x32315659 = 'YV12'; 0x0000000000000000 = LINEAR
		0x32315659 = 'YV12'; 0x0100000000000001 = INTEL_X_TILED
		0x32315659 = 'YV12'; 0x0100000000000002 = INTEL_Y_TILED
		0x32315659 = 'YV12'; 0x00ffffffffffffff = INVALID
		0x30313253 = 'S210'; 0x0000000000000000 = LINEAR
		0x30313253 = 'S210'; 0x0100000000000001 = INTEL_X_TILED
		0x30313253 = 'S210'; 0x0100000000000002 = INTEL_Y_TILED
		0x30313253 = 'S210'; 0x00ffffffffffffff = INVALID
		0x34325559 = 'YU24'; 0x0000000000000000 = LINEAR
		0x34325559 = 'YU24'; 0x0100000000000001 = INTEL_X_TILED
		0x34325559 = 'YU24'; 0x0100000000000002 = INTEL_Y_TILED
		0x34325559 = 'YU24'; 0x00ffffffffffffff = INVALID
		0x38344241 = 'AB48'; 0x0000000000000000 = LINEAR
		0x38344241 = 'AB48'; 0x0100000000000001 = INTEL_X_TILED
		0x38344241 = 'AB48'; 0x0100000000000002 = INTEL_Y_TILED
		0x38344241 = 'AB48'; 0x0100000000000004 = INTEL_Y_TILED_CCS
		0x38344241 = 'AB48'; 0x00ffffffffffffff = INVALID
		0x32315559 = 'YU12'; 0x0000000000000000 = LINEAR
		0x32315559 = 'YU12'; 0x0100000000000001 = INTEL_X_TILED
		0x32315559 = 'YU12'; 0x0100000000000002 = INTEL_Y_TILED
		0x32315559 = 'YU12'; 0x00ffffffffffffff = INVALID
		0x32313259 = 'Y212'; 0x0000000000000000 = LINEAR
		0x32313259 = 'Y212'; 0x0100000000000001 = INTEL_X_TILED
		0x32313259 = 'Y212'; 0x0100000000000002 = INTEL_Y_TILED
		0x32313259 = 'Y212'; 0x00ffffffffffffff = INVALID
		0x30333050 = 'P030'; 0x0000000000000000 = LINEAR
		0x30333050 = 'P030'; 0x0100000000000001 = INTEL_X_TILED
		0x30333050 = 'P030'; 0x0100000000000002 = INTEL_Y_TILED
		0x30333050 = 'P030'; 0x00ffffffffffffff = INVALID
		0x39555659 = 'YVU9'; 0x0000000000000000 = LINEAR
		0x39555659 = 'YVU9'; 0x0100000000000001 = INTEL_X_TILED
		0x39555659 = 'YVU9'; 0x0100000000000002 = INTEL_Y_TILED
		0x39555659 = 'YVU9'; 0x00ffffffffffffff = INVALID
		0x36315659 = 'YV16'; 0x0000000000000000 = LINEAR
		0x36315659 = 'YV16'; 0x0100000000000001 = INTEL_X_TILED
		0x36315659 = 'YV16'; 0x0100000000000002 = INTEL_Y_TILED
		0x36315659 = 'YV16'; 0x00ffffffffffffff = INVALID
		0x38385247 = 'GR88'; 0x0000000000000000 = LINEAR
		0x38385247 = 'GR88'; 0x0100000000000001 = INTEL_X_TILED
		0x38385247 = 'GR88'; 0x0100000000000002 = INTEL_Y_TILED
		0x38385247 = 'GR88'; 0x00ffffffffffffff = INVALID
		0x32313453 = 'S412'; 0x0000000000000000 = LINEAR
		0x32313453 = 'S412'; 0x0100000000000001 = INTEL_X_TILED
		0x32313453 = 'S412'; 0x0100000000000002 = INTEL_Y_TILED
		0x32313453 = 'S412'; 0x00ffffffffffffff = INVALID
		0x48344258 = 'XB4H'; 0x0000000000000000 = LINEAR
		0x48344258 = 'XB4H'; 0x0100000000000001 = INTEL_X_TILED
		0x48344258 = 'XB4H'; 0x0100000000000002 = INTEL_Y_TILED
		0x48344258 = 'XB4H'; 0x0100000000000004 = INTEL_Y_TILED_CCS
		0x48344258 = 'XB4H'; 0x00ffffffffffffff = INVALID
		0x32313050 = 'P012'; 0x0000000000000000 = LINEAR
		0x32313050 = 'P012'; 0x0100000000000001 = INTEL_X_TILED
		0x32313050 = 'P012'; 0x0100000000000002 = INTEL_Y_TILED
		0x32313050 = 'P012'; 0x00ffffffffffffff = INVALID
	tranche
		target device: 0xE280 (/dev/dri/card1 or /dev/dri/renderD128)
		flags: none
		formats (fourcc) and modifiers (names):
		0x3631564e = 'NV16'; 0x0000000000000000 = LINEAR
		0x3631564e = 'NV16'; 0x0100000000000001 = INTEL_X_TILED
		0x3631564e = 'NV16'; 0x0100000000000002 = INTEL_Y_TILED
		0x3631564e = 'NV16'; 0x00ffffffffffffff = INVALID
		0x56555941 = 'AYUV'; 0x0000000000000000 = LINEAR
		0x56555941 = 'AYUV'; 0x0100000000000001 = INTEL_X_TILED
		0x56555941 = 'AYUV'; 0x0100000000000002 = INTEL_Y_TILED
		0x56555941 = 'AYUV'; 0x00ffffffffffffff = INVALID
		0x56555958 = 'XYUV'; 0x0000000000000000 = LINEAR
		0x56555958 = 'XYUV'; 0x0100000000000001 = INTEL_X_TILED
		0x56555958 = 'XYUV'; 0x0100000000000002 = INTEL_Y_TILED
		0x56555958 = 'XYUV'; 0x00ffffffffffffff = INVALID
		0x56595559 = 'YUYV'; 0x0000000000000000 = LINEAR
		0x56595559 = 'YUYV'; 0x0100000000000001 = INTEL_X_TILED
		0x56595559 = 'YUYV'; 0x0100000000000002 = INTEL_Y_TILED
		0x56595559 = 'YUYV'; 0x00ffffffffffffff = INVALID
		0x3432564e = 'NV24'; 0x0000000000000000 = LINEAR
		0x3432564e = 'NV24'; 0x0100000000000001 = INTEL_X_TILED
		0x3432564e = 'NV24'; 0x0100000000000002 = INTEL_Y_TILED
		0x3432564e = 'NV24'; 0x00ffffffffffffff = INVALID
		0x55595659 = 'YVYU'; 0x0000000000000000 = LINEAR
		0x55595659 = 'YVYU'; 0x0100000000000001 = INTEL_X_TILED
		0x55595659 = 'YVYU'; 0x0100000000000002 = INTEL_Y_TILED
		0x55595659 = 'YVYU'; 0x00ffffffffffffff = INVALID
		0x3234564e = 'NV42'; 0x0000000000000000 = LINEAR
		0x3234564e = 'NV42'; 0x0100000000000001 = INTEL_X_TILED
		0x3234564e = 'NV42'; 0x0100000000000002 = INTEL_Y_TILED
		0x3234564e = 'NV42'; 0x00ffffffffffffff = INVALID
		0x34325258 = 'XR24'; 0x0000000000000000 = LINEAR
		0x34325258 = 'XR24'; 0x0100000000000001 = INTEL_X_TILED
		0x34325258 = 'XR24'; 0x0100000000000002 = INTEL_Y_TILED
		0x34325258 = 'XR24'; 0x0100000000000004 = INTEL_Y_TILED_CCS
		0x34325258 = 'XR24'; 0x00ffffffffffffff = INVALID
		0x3231564e = 'NV12'; 0x0000000000000000 = LINEAR
		0x3231564e = 'NV12'; 0x0100000000000001 = INTEL_X_TILED
		0x3231564e = 'NV12'; 0x0100000000000002 = INTEL_Y_TILED
		0x3231564e = 'NV12'; 0x00ffffffffffffff = INVALID
		0x3136564e = 'NV61'; 0x0000000000000000 = LINEAR
		0x3136564e = 'NV61'; 0x0100000000000001 = INTEL_X_TILED
		0x3136564e = 'NV61'; 0x0100000000000002 = INTEL_Y_TILED
		0x3136564e = 'NV61'; 0x00ffffffffffffff = INVALID
		0x34324258 = 'XB24'; 0x0000000000000000 = LINEAR
		0x34324258 = 'XB24'; 0x0100000000000001 = INTEL_X_TILED
		0x34324258 = 'XB24'; 0x0100000000000002 = INTEL_Y_TILED
		0x34324258 = 'XB24'; 0x0100000000000004 = INTEL_Y_TILED_CCS
		0x34324258 = 'XB24'; 0x00ffffffffffffff = INVALID
		0x34324241 = 'AB24'; 0x0000000000000000 = LINEAR
		0x34324241 = 'AB24'; 0x0100000000000001 = INTEL_X_TILED
		0x34324241 = 'AB24'; 0x0100000000000002 = INTEL_Y_TILED
		0x34324241 = 'AB24'; 0x0100000000000004 = INTEL_Y_TILED_CCS
		0x34324241 = 'AB24'; 0x00ffffffffffffff = INVALID
		0x34325241 = 'AR24'; 0x0000000000000000 = LINEAR
		0x34325241 = 'AR24'; 0x0100000000000001 = INTEL_X_TILED
		0x34325241 = 'AR24'; 0x0100000000000002 = INTEL_Y_TILED
		0x34325241 = 'AR24'; 0x0100000000000004 = INTEL_Y_TILED_CCS
		0x34325241 = 'AR24'; 0x00ffffffffffffff = INVALID
		0x59555956 = 'VYUY'; 0x0000000000000000 = LINEAR
		0x59555956 = 'VYUY'; 0x0100000000000001 = INTEL_X_TILED
		0x59555956 = 'VYUY'; 0x0100000000000002 = INTEL_Y_TILED
		0x59555956 = 'VYUY'; 0x00ffffffffffffff = INVALID
		0x59565955 = 'UYVY'; 0x0000000000000000 = LINEAR
		0x59565955 = 'UYVY'; 0x0100000000000001 = INTEL_X_TILED
		0x59565955 = 'UYVY'; 0x0100000000000002 = INTEL_Y_TILED
		0x59565955 = 'UYVY'; 0x00ffffffffffffff = INVALID
		0x3132564e = 'NV21'; 0x0000000000000000 = LINEAR
		0x3132564e = 'NV21'; 0x0100000000000001 = INTEL_X_TILED
		0x3132564e = 'NV21'; 0x0100000000000002 = INTEL_Y_TILED
		0x3132564e = 'NV21'; 0x00ffffffffffffff = INVALID
	tranche
		target device: 0xE280 (/dev/dri/card1 or /dev/dri/renderD128)
		flags: none
		formats (fourcc) and modifiers (names):
		0x30334258 = 'XB30'; 0x0000000000000000 = LINEAR
		0x30334258 = 'XB30'; 0x0100000000000001 = INTEL_X_TILED
		0x30334258 = 'XB30'; 0x0100000000000002 = INTEL_Y_TILED
		0x30334258 = 'XB30'; 0x00ffffffffffffff = INVALID
		0x30334241 = 'AB30'; 0x0000000000000000 = LINEAR
		0x30334241 = 'AB30'; 0x0100000000000001 = INTEL_X_TILED
		0x30334241 = 'AB30'; 0x0100000000000002 = INTEL_Y_TILED
		0x30334241 = 'AB30'; 0x00ffffffffffffff = INVALID
		0x30335241 = 'AR30'; 0x0000000000000000 = LINEAR
		0x30335241 = 'AR30'; 0x0100000000000001 = INTEL_X_TILED
		0x30335241 = 'AR30'; 0x0100000000000002 = INTEL_Y_TILED
		0x30335241 = 'AR30'; 0x00ffffffffffffff = INVALID
		0x30313050 = 'P010'; 0x0000000000000000 = LINEAR
		0x30313050 = 'P010'; 0x0100000000000001 = INTEL_X_TILED
		0x30313050 = 'P010'; 0x0100000000000002 = INTEL_Y_TILED
		0x30313050 = 'P010'; 0x00ffffffffffffff = INVALID
		0x30335258 = 'XR30'; 0x0000000000000000 = LINEAR
		0x30335258 = 'XR30'; 0x0100000000000001 = INTEL_X_TILED
		0x30335258 = 'XR30'; 0x0100000000000002 = INTEL_Y_TILED
		0x30335258 = 'XR30'; 0x00ffffffffffffff = INVALID
interface: 'xdg_wm_base',                                version:  6, name: 61
interface: 'zwlr_layer_shell_v1',                        version:  5, name: 62
interface: 'org_kde_kwin_keystate',                      version:  5, name: 63
interface: 'wl_output',                                  version:  4, name: 64
	name: eDP-1
	description: Built-in Screen
	x: 0, y: 0, scale: 1,
	physical_width: 344 mm, physical_height: 193 mm,
	make: 'AU Optronics', model: 'eDP-1',
	subpixel_orientation: unknown, output_transform: normal,
	mode:
		width: 1920 px, height: 1080 px, refresh: 60.052 Hz,
		flags: current
interface: 'wp_drm_lease_device_v1',                     version:  1, name: 65
	path: /dev/dri/card1
interface: 'kde_output_order_v1',                        version:  1, name: 66
interface: 'wp_linux_drm_syncobj_manager_v1',            version:  1, name: 67
interface: 'zwp_text_input_manager_v2',                  version:  1, name: 68
interface: 'zwp_text_input_manager_v3',                  version:  2, name: 69
interface: 'zkde_screencast_unstable_v1',                version:  6, name: 70
interface: 'org_kde_kwin_slide_manager',                 version:  1, name: 71
interface: 'xdg_system_bell_v1',                         version:  1, name: 72
```
