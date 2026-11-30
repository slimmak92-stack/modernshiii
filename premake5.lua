workspace "dualpass"
	configurations { "Release", "Debug" }
	location "build"
	platforms { "x32" }

	includedirs { "src", "src/imgui", "src/port", "src/port/obj", os.getenv("RWSDK36") }
	files { "src/*.*", "src/imgui/*.cpp", "src/imgui/*.h", "src/port/**.cpp", "src/port/**.h" }   -- + ModernDisplay D3D11 port (src/port)   -- Dear ImGui for the in-game menu (see readme.md)
	removefiles { "src/*.hlsl", "src/port/**.hlsl", "src/imgui/imgui_demo.cpp" }

project "dualpass"
	kind "SharedLib"
	language "C++"
	targetdir "bin/%{cfg.buildcfg}"
	targetextension ".asi"
	characterset "MBCS"
	buildoptions { "/Zc:threadSafeInit-", "/utf-8" }
	cppdialect "C++20"      -- the port needs C++20 (the GitHub workflow compiles the two groups with separate flags instead)
	defines { "NOMINMAX" }
	flags { "StaticRuntime" }
	links { "imm32", "dinput8", "dxguid", "d3d11", "dxgi", "ole32", "windowscodecs", "gdi32" }   -- Dear ImGui Win32 backend (IME) + DirectInput (blocks game input while the menu is open)
	-- compile the AO shaders into headers (fxc comes with the Windows SDK)
	prebuildcommands {
		'if not exist ..\\src\\port\\obj mkdir ..\\src\\port\\obj',
		'fxc /nologo /WX /O3 /T ps_2_0 /E main /Vn kPlayerMaterialPS /Fh ..\\src\\port\\obj\\player_material_bc.h ..\\src\\port\\gfx\\shaders\\player_material.hlsl',
		'fxc /nologo /WX /O3 /T cs_5_0 /E main /Vn kDepthPyramidCS /Fh ..\\src\\port\\obj\\depth_pyramid_cs_bc.h ..\\src\\port\\gfx\\shaders\\depth_pyramid_cs.hlsl',
		'fxc /nologo /WX /O3 /T vs_4_0 /E vs_ffp_3d /Vn kFfp3dVS /Fh ..\\src\\port\\obj\\ffp_3d_vs_bc.h ..\\src\\port\\gfx\\shaders\\d3d11_ffp.hlsl',
		'fxc /nologo /WX /O3 /T vs_4_0 /E vs_ffp_3d_inst /Vn kFfp3dInstVS /Fh ..\\src\\port\\obj\\ffp_3d_inst_vs_bc.h ..\\src\\port\\gfx\\shaders\\d3d11_ffp.hlsl',
		'fxc /nologo /WX /O3 /T vs_4_0 /E vs_ffp_2d /Vn kFfp2dVS /Fh ..\\src\\port\\obj\\ffp_2d_vs_bc.h ..\\src\\port\\gfx\\shaders\\d3d11_ffp.hlsl',
		'fxc /nologo /WX /O3 /T vs_4_0 /E vs_ffp_2d_batch /Vn kFfp2dBatchVS /Fh ..\\src\\port\\obj\\ffp_2d_batch_vs_bc.h ..\\src\\port\\gfx\\shaders\\d3d11_ffp.hlsl',
		'fxc /nologo /WX /O3 /T ps_4_0 /E ps_ffp /Vn kFfpPS /Fh ..\\src\\port\\obj\\ffp_ps_bc.h ..\\src\\port\\gfx\\shaders\\d3d11_ffp.hlsl',
		'fxc /nologo /WX /O3 /T ps_4_0 /E ps_ffp_1tex_fast /Vn kFfp1TexFastPS /Fh ..\\src\\port\\obj\\ffp_1tex_fast_ps_bc.h ..\\src\\port\\gfx\\shaders\\d3d11_ffp.hlsl',
		'fxc /nologo /WX /O3 /T ps_4_0 /E ps_ffp_1tex_fog_at /Vn kFfp1TexFogAtPS /Fh ..\\src\\port\\obj\\ffp_1tex_fog_at_ps_bc.h ..\\src\\port\\gfx\\shaders\\d3d11_ffp.hlsl',
		'fxc /nologo /WX /O3 /T ps_4_0 /E ps_ffp_notex /Vn kFfpNoTexPS /Fh ..\\src\\port\\obj\\ffp_notex_ps_bc.h ..\\src\\port\\gfx\\shaders\\d3d11_ffp.hlsl',
		'fxc /nologo /WX /O3 /T ps_4_0 /E ps_ffp_2d_batch /Vn kFfp2dBatchPS /Fh ..\\src\\port\\obj\\ffp_2d_batch_ps_bc.h ..\\src\\port\\gfx\\shaders\\d3d11_ffp.hlsl',
		'fxc /nologo /WX /O3 /T vs_4_0 /E vs_blit /Vn kUtilBlitVS /Fh ..\\src\\port\\obj\\util_blit_vs_bc.h ..\\src\\port\\gfx\\shaders\\d3d11_ffp.hlsl',
		'fxc /nologo /WX /O3 /T ps_4_0 /E ps_blit /Vn kUtilBlitPS /Fh ..\\src\\port\\obj\\util_blit_ps_bc.h ..\\src\\port\\gfx\\shaders\\d3d11_ffp.hlsl',
		'fxc /nologo /WX /O3 /T ps_4_0 /E ps_simple_blit /Vn kSimpleBlitPS /Fh ..\\src\\port\\obj\\simple_blit_ps_bc.h ..\\src\\port\\gfx\\shaders\\d3d11_ffp.hlsl',
		'fxc /nologo /WX /O3 /T vs_4_0 /E vs_clear /Vn kUtilClearVS /Fh ..\\src\\port\\obj\\util_clear_vs_bc.h ..\\src\\port\\gfx\\shaders\\d3d11_ffp.hlsl',
		'fxc /nologo /WX /O3 /T ps_4_0 /E ps_clear /Vn kUtilClearPS /Fh ..\\src\\port\\obj\\util_clear_ps_bc.h ..\\src\\port\\gfx\\shaders\\d3d11_ffp.hlsl',
		'fxc /nologo /O3 /T vs_3_0 /E VSMain /Vn g_vsQuad /Fh ..\\src\\ssao_vs.h ..\\src\\ssao.hlsl',
		'fxc /nologo /O3 /T ps_3_0 /E PSAO /Vn g_psAO0 /D NDIR=4 /D NSTEP=4 /Fh ..\\src\\ssao_ps_ao0.h ..\\src\\ssao.hlsl',
		'fxc /nologo /O3 /T ps_3_0 /E PSAO /Vn g_psAO1 /D NDIR=8 /D NSTEP=4 /Fh ..\\src\\ssao_ps_ao1.h ..\\src\\ssao.hlsl',
		'fxc /nologo /O3 /T ps_3_0 /E PSAO /Vn g_psAO2 /D NDIR=8 /D NSTEP=4 /Fh ..\\src\\ssao_ps_ao2.h ..\\src\\ssao.hlsl',
		'fxc /nologo /O3 /T vs_3_0 /E VSMain /Vn g_vsSharpen /Fh ..\\src\\sharpen_vs.h ..\\src\\post_sharpen.hlsl',
		'fxc /nologo /O3 /T ps_3_0 /E PSSharpen /Vn g_psSharpen /Fh ..\\src\\sharpen_ps.h ..\\src\\post_sharpen.hlsl',
		'fxc /nologo /O3 /T vs_3_0 /E VSMain /Vn g_vsFx /Fh ..\\src\\fx_vs.h ..\\src\\fx.hlsl',
		'fxc /nologo /O3 /T ps_3_0 /E PSBright /Vn g_psFxBright /Fh ..\\src\\fx_ps_bright.h ..\\src\\fx.hlsl',
		'fxc /nologo /O3 /T ps_3_0 /E PSBlur /Vn g_psFxBlur /Fh ..\\src\\fx_ps_blur.h ..\\src\\fx.hlsl',
		'fxc /nologo /O3 /T ps_3_0 /E PSBloom /Vn g_psFxBloom /Fh ..\\src\\fx_ps_bloom.h ..\\src\\fx.hlsl',
		'fxc /nologo /O3 /T ps_3_0 /E PSHaze /Vn g_psFxHaze /Fh ..\\src\\fx_ps_haze.h ..\\src\\fx.hlsl',
		'fxc /nologo /O3 /T ps_3_0 /E PSBlur /Vn g_psBlur /Fh ..\\src\\ssao_ps_blur.h ..\\src\\ssao.hlsl',
		'fxc /nologo /O3 /T ps_3_0 /E PSComp /Vn g_psComp /Fh ..\\src\\ssao_ps_comp.h ..\\src\\ssao.hlsl',
	}

	filter "configurations:Release"
		defines { "NDEBUG" }
		optimize "On"
	filter "configurations:Debug"
		defines { "DEBUG" }
		symbols "On"
