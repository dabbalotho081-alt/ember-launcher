#!/usr/bin/env python3
"""Build the Ember Launcher's ready-made data folder ("seed").

The seed holds the launcher config and the bundled profiles (instances).
Every mod is downloaded from Modrinth's CDN and checked against its sha512
before it is kept, so a changed or corrupted file stops the build.

Usage: make_seed.py <output dir> <path to ember-client jar>
"""
import hashlib, json, os, sys, urllib.request

OUT = sys.argv[1]
HUD_JAR = sys.argv[2]
# The Ember client built against 26.4. Optional: if that build failed, the 26.4 profile ships without it.
HUD_JAR_26_4 = sys.argv[3] if len(sys.argv) > 3 and os.path.isfile(sys.argv[3]) else None
if HUD_JAR_26_4 is None:
    print("Note: no Ember client jar for 26.4, so the 26.4 profile ships without it")
# The Ember client ported to 1.21.11. Optional in the same way.
HUD_JAR_1_21_11 = sys.argv[4] if len(sys.argv) > 4 and os.path.isfile(sys.argv[4]) else None
if HUD_JAR_1_21_11 is None:
    print("Note: no Ember client jar for 1.21.11, so the 1.21.11 profile ships without it")
CDN = "https://cdn.modrinth.com/data/"

def m(path, size, sha512):
    return (CDN + path, size, sha512)

MODS_26_2 = [
    m("P7dR8mSH/versions/DObWGuFb/fabric-api-0.161.2%2B26.2.jar", 2574552, "65591eb493e3061a1b1a626ccd97af6f40cf7d5884eea1a7ec98200b026028090ab9b922ad1f4287a1e4ada213979f928467dc474ad70e655c1a48ef462f8271"),
    m("AANobbMI/versions/ptevCkYt/sodium-fabric-0.9.4%2Bmc26.2.jar", 1919209, "2785909f8c834ea867084af1b5b172be770e59e015dacacff9cf3ba36b152fc80646353f5a93cadd03ab23833d3093c8be520267545dac8b6abc0addc57da40a"),
    m("gvQqBUqZ/versions/f7vZ0VWU/lithium-fabric-0.25.3%2Bmc26.2.jar", 912850, "148b638f3c6229fbaf487120a2344a0af5e411a5aa6533d5db9d75da0a8c0d8304f63eb4cca13f4d03b2c9b4c23d559dd74c1d832422ef8a3087bd005e62a8bd"),
    m("uXXizFIs/versions/d5ddUdiB/ferritecore-9.0.0-fabric.jar", 72677, "d81fa97e11784c19d42f89c2f433831d007603dd7193cee45fa177e4a6a9c52b384b198586e04a0f7f63cd996fed713322578bde9a8db57e1188854ae5cbe584"),
    m("5ZwdcRci/versions/PzdmDwx6/ImmediatelyFast-Fabric-1.16.6%2B26.2.jar", 108472, "dc7950874ae3451af60e279292d60d87050744cfb730155dfa66e161b8fc3365351d99139d39f27606394f218616a6c3a26dd968725a00cc44f1b8ca3f54ea44"),
    m("NNAgCjsB/versions/Ninn8CgH/entityculling-fabric-1.12.3-mc26.2.jar", 1525474, "38c8648762062722f510ff7c61cba6e5c03dbaa601566d9752611eb699964a21637de6ffb910337cc173cf35cb28f8ecf6be34394e27b6722a00175b77335f44"),
    m("mOgUt4GM/versions/tYTaNv6M/modmenu-20.0.5.jar", 858928, "2b33d7977575428211a9ed9c9a26da68e862475d2e3ba6439758557cd9579c48672549a721b4978e953b5ab420cc1fc9de84642f71ef5e4bbd2d97b56fa72a5f"),
    # More video options for Sodium (fog, animations, particles, FPS display and more).
    m("PtjYWJkn/versions/JLwO95QA/sodium-extra-fabric-0.9.6%2Bmc26.2.jar", 502171, "598668529a084e6a0e5b36645dd963c8d02c322773c3b2d0b439223ba61a4d438d70ac8ab3d99c2a207d1fe24d11630f3fba04d63ed9dbe1697ee0447db29c98"),
    # A tidier, searchable Video Settings screen for Sodium.
    m("Bh37bMuy/versions/fZ8fhgCc/reeses-sodium-options-fabric-2.2.9%2Bmc26.2.jar", 268482, "2e4d780069a9e09262cc11152c25bd6778715fa313c6e800c35f9b38da923a35fc83805498bd2b3f17f58c77aa3403ad26161cc7d7a42bbe7fe5a1fec11bccff"),
    # Skips drawing hidden leaf faces inside trees, a big FPS gain in forests.
    # MidnightLib: the settings library Cull Leaves needs (without it the profile won't start).
    m("codAaoxh/versions/DhKqg0Y8/midnightlib-fabric-1.10.1%2B26.2.jar", 66569, "6abb1971cbf185448ad8f491a5da9c6cf8d110eb355c1afa8b88a80fdf3c40c04b439306d6632e53714064bb7ebb33709c4904211cabd51d62b3b6d05cfc6831"),
    m("GNxdLCoP/versions/iDsSBWPv/cullleaves-fabric-4.1.2%2B26.2.jar", 93600, "147d851e80aa593592da72e86470af548c3530e5f9ab6d6b6bbd871983c5dbd3f706535968e5471e23579802e5b8e033acb8551d97a85b4e70dcb0e3d32e07e7"),
    m("eXts2L7r/versions/NDqH16LT/placeholder-api-3.1.0-beta.1%2B26.2.jar", 254973, "07b6fc802559d54ec6577f6e2788926ef391d755206c2bfb0528280977885cae4bc0c517d8a53eb6f34092015ebe6c41210627d255aa6504662daefa8fb76397"),
    # Lowers FPS and CPU/GPU use while the game window is in the background or minimized.
    m("LQ3K71Q1/versions/Sv2umZQf/dynamic-fps-3.11.11%2Bminecraft-26.2.0-fabric.jar", 190167, "bbd98e33eec00923313e84205462b9891b183cda4badfc1299be47d90f49b870fa361470535931a411c2f5119e0f91929e145e40404ff6886ea857c74d352d37"),
    # Faster, lighter networking code (helps on servers).
    m("fQEb0iXm/versions/5WeL0Nkz/krypton-0.3.1.jar", 268842, "b8d9af34cd0050493afb8a6232cb8f785daa9d8887b7045f6e6a53c6bb9b5ffc4318fd9b0347a940eacfeba4773f10cb80ae0be1e79ce4c1888f96eda21e564e"),
    # FSR upscaling (AMD FidelityFX Super Resolution), switched on and off in Ember options > Video.
    m("Hf3Qz2H3/versions/Db25CEsf/super_resolution-fabric-26.2-0.9.3-alpha.2%2Bopengl.jar", 27481582, "0abbb7a3ac9ef37a8a43ba60c0e5c8a82ea881422308778fe657d9371ddcf9ade7d86aaa5480058fa9ee1894d7684a56b589787553d6793f8f98ffa6ee399bc8"),
    # Frame generation on any graphics card (Blend Frames, MIT), switched in Ember options > Video.
    m("SobovMmh/versions/zyx5hXCv/blend-frames-fabric-26.2-1.7.2.jar", 45126, "ffa7c59db9d5dc449c101ea8e3073a618c824f84b80557659d9a79ccc0fc8a08d50efbd211a122b4b6f3d7fd5310f7ed95bb249b45371c4690d3fccbd1f0b680"),
    # Small client-side render and tick optimizations.
    m("g96Z4WVZ/versions/Yvs8Kmgr/BadOptimizations-3.0.2-26.1-4.jar", 75769, "717e0f5c2ff2cad37a796c08e3907e47ffb0ee936570bab5999a8b24e12c44323d00281c6070c0f363ebcdebd71627549fe80cf148e803669c78626409a30dc0"),
    # Faster lighting engine (the successor to Starlight): chunks light up and load quicker.
    m("Ps1zyz6x/versions/FuGn0NlI/ScalableLux-0.2.1%2Bfabric.2b08348-all.jar", 183405, "46cc3df58ad2723fb7f925da0e380e22481e15ceb0e61fbd7947f48d2902e7a67ae4d2d22df4faab4e3140ccf79aa9f59d91ec9959bd6e2afbf0fb90970a02fc"),
    # Cloth Config: the settings library FastQuit and BetterF3 need.
    m("9s6osm5g/versions/22sdCgYy/cloth-config-26.2.171.jar", 1136028, "b6c9b7dcf5775887d8416c7741372967a48bbad526ededd147e1814153893f8d9265d451023f543540719b6768a8c9d5ffba57abaccffb6fa12832a9bc5f9eb3"),
    # Leaving a world is instant: it saves in the background while you're back at the title screen.
    m("x1hIzbuY/versions/ZZ5dfboC/fastquit-3.1.5%2Bmc26.2.jar", 63310, "cb6e3547e3fd3c6df75cfa8bf948ded35e4ed7ccb81c401184c4f02c4b0694a141c673b238605e8719b4b48d2ba90616a3b921344cde2d68b58da3e33edca477"),
    # Fixes dozens of known game bugs (stuck keys, visual glitches and more).
    m("QwxR6Gcd/versions/p9lCmVmH/debugify-26.2.0.1.jar", 371602, "83ab90cdabee7e9994a8ef80be9ede971a8508157f176a61b5e13b34cb38d68f8d3f245946822bffcd32c064257da59ced8a438ed5f681ec9721255b7f4f434d"),
    # Shows how much a food fills you up, and your hidden saturation.
    m("EsAfCjCV/versions/uo5bAN1Y/appleskin-fabric-mc26.2-3.0.10.jar", 181627, "ddf31d8fe239f66760632606221a9ea55d31907a9f7f8667331929cad348457ec2199cb90d410ee1a06e36bafc01a3bf152a06fd3c9b9e46f50841240875832b"),
    # Faster inventory handling: drag and scroll to move stacks.
    m("aC3cM3Vq/versions/jOiTBIaB/MouseTweaks-fabric-mc26.2-2.31.jar", 75872, "bc77723465dc4aef7a3a8fa2fea3641df1e6ba7cc8a2d86cd2659ef65ca661f6a763d3997fdaed1f8ff6c78a4c6061f8074160ca3162a29021735779a6c55e46"),
    # Joins nearby XP orbs into one, so big farms and fights draw far fewer entities.
    m("Wnxd13zP/versions/dEMopoOJ/Clumps-fabric-26.2-26.2.1.jar", 19950, "a57044f0c9a07b19cd38b85528fd6b3958600c3ed1568d8a7ce32a7a473570362861ef433be4f23b02a43c05d658e9a5a71f9218fbdb963ae76a1714a0439fbe"),
    # A cleaner, easier to read F3 debug screen.
    m("8shC1gFX/versions/TVXtAI9s/BetterF3-19.0.1-Fabric-26.2.jar", 719166, "10bd5bab69c86a267722c134f5e3fcbd681d523cb49ec77f7f42bc60fb98b68638309fc002cbf54cc2c566127e31c19aaa6db92d657312cac8263496d56874d3"),
    # Iris is left out of 26.2 for now: the newest Iris for 26.2 (1.11.4) is broken by Sodium 0.9.4, so the
    # profile would not start. Shaders work in the Ember 26.4 and Ember 1.21.11 profiles.
    # More mods (Dec 15): Language Reload (faster start), Fast IP Ping (quicker server list), Cubes Without
    # Borders (borderless fullscreen, good with Lossless Scaling), Continuity (connected textures for packs),
    # Entity Texture Features (resource pack mob textures), Chat Heads and BetterGrassify.
    # Better Block Entities is left out here: its 26.2 build is too old for Sodium 0.9.4.
    m("uLbm7CG6/versions/doGx6rSt/language-reload-1.7.8%2B26.2.jar", 79500, "a52f0276f737bec32374a9db82677411483854ccb700502db8b9d8d9074d47408a8c3cbb44dc858b1192f58d5a59aa98031416876cc91d5ad5ae18fc03f33468"),
    m("9mtu0sUO/versions/3wsfZPOy/fast-ip-ping-v1.0.13-mc26.2.jar", 11321, "b22b0b06c35738d1f324b1b788c50d2423b9c53c4a1e50836114ada54345674792eeff292b0f5db6ec269b8e9000b426c8a7ba0b033e22a01255404d68de08e7"),
    m("ETlrkaYF/versions/ZM0HUAhK/cwb-5.0.0%2B26.2.jar", 95279, "ccd86e34dc252d59ec8ef5bbba0fb7f23f04facc4028e07b0bb6e8e0cf19b27c94a4c355886f9addd0a472ede0b21d19f95626fffb0b1ee4ce3d005b210e4cce"),
    m("1IjD5062/versions/mgUN5Xz2/continuity-3.0.1%2B26.2.jar", 1040013, "3436b39fcdddce87f8eda0f35095067477636df2667195df3cb8eae2d002d3ff8ac44de97332668ee50e13ad91be5c532cbc6121878f1e6c904c98c1c9c67c0b"),
    m("BVzZfTc1/versions/iq30A0VU/entity_texture_features-7.2.9-26.2-fabric.jar", 808937, "a742c6694e81f0804cdd7a1a8f2de8b1a24cda96298c2eda1c1a5a836aa6ab2e03aa601afd9ce95327a59bec635077083fad939d065b00864c1c1c8612716895"),
    m("Wb5oqrBJ/versions/dQkQFVxA/chat_heads-1.3.3-fabric-26.1.jar", 98565, "b5687d8898948526aa37ed2e6982a1a1b2d1829a6a2b82aeb11d8cf9148fd2c35e6a329c104eeb5d377b0b353a69635044bd01596a10b5b2be38d9fd5cd11ff9"),
    m("m5T5xmUy/versions/r4yqxYQl/BetterGrassify-1.8.7%2Bfabric.26.2.jar", 88858, "7b70e796cea2ee57a6022108092517b6aa39d5a19b8da1de26685ae53b8fbb4717cd91ee1d232c54efa8e210ebe9b760d3dab79bf9a5fdb5ae75d97b461a1fab"),
]

MODS_26_4 = [
    m("P7dR8mSH/versions/7GNp109z/fabric-api-0.169.4%2B26.4.jar", 1839181, "2fedf0a73f9cee4470fd84c3e6b39413f0a04d84d7a490ea47670747fb026d42d58fae04dd45113ce86e4f6f22fa52bf850d999af68e4260d3df8bde6ddc7dbb"),
    m("AANobbMI/versions/Q5eO2uNw/sodium-fabric-0.9.4%2Bmc26.4.jar", 2228088, "e4dea8840af5397584f0b665b6acc551ce0170e41f47428b11f18755269203c7ab3133d89e171ea28af14dfdad279e328252246e7d1d137315e258df6cb3f391"),
    m("gvQqBUqZ/versions/TeGISspc/lithium-fabric-0.27.0%2Bmc26.4.jar", 922379, "1d0913abd81d71841010208f813e9c641a3072ee85a28f2fedc10138ac83d4a395270b624f7157431d31f73bfe2207c367ac82aa436963a62c0e69ed40ede0d6"),
    m("uXXizFIs/versions/d5ddUdiB/ferritecore-9.0.0-fabric.jar", 72677, "d81fa97e11784c19d42f89c2f433831d007603dd7193cee45fa177e4a6a9c52b384b198586e04a0f7f63cd996fed713322578bde9a8db57e1188854ae5cbe584"),
    m("5ZwdcRci/versions/VMPIPJjH/ImmediatelyFast-Fabric-1.18.0%2B26.4.jar", 105392, "b17df2327e6053c9568cbee7bcd0f283b93f9520ebc70b5cfcd1499261ef8253d6216d932b1a288b561b2809c35804688df7f6948dae16f55a733d0b8be9895f"),
    m("NNAgCjsB/versions/kPeEL9g4/entityculling-fabric-1.12.3-mc26.4.jar", 1525850, "5daf2bded02d9c6648bea87febe9d2d5a870b66c36057543126bfb16efe10201ade14fd86a0627c4216f080c2f1cee405217205595d0cba51ef593e5de39d44f"),
    # The same extras as 26.2 Max where a 26.4 release exists (checked on Modrinth, Dec 15).
    # Mod Menu for 26.4 is a release candidate; it's only the mod list screen.
    m("mOgUt4GM/versions/hlDwy5VJ/modmenu-22.0.0-rc.1.jar", 897364, "b22f11533868624e29e2d5127e683b8f0bc85f1692b40a18c7830f230bb9e5ae4fbb6f25339eef5ce55f15628fd25f75faf45c4620ead34cb5dc666d57984763"),
    m("PtjYWJkn/versions/ay38rG5p/sodium-extra-fabric-0.9.9%2Bmc26.4.jar", 484374, "6afeba4628febd30677dedad78aba5b8cf2752da4b5363107828ab48bc3ad9f2027a1bdd475b9a72cf31c1de29a6129fc317aad8fb0472064832ae0f5bd568df"),
    m("Bh37bMuy/versions/Yswi3f0r/reeses-sodium-options-fabric-2.2.9%2Bmc26.4.jar", 251176, "498a89b4135723721b315533414d7bf2518b11466752e95a4889af06212a80ffeda4d2eca2ccd5105221d5592ae2892d300b4d13f8ea1dfdc7bc9569a58294df"),
    m("codAaoxh/versions/n4pHdjGi/midnightlib-fabric-1.10.1%2B26.4.jar", 66274, "99cd2f837c1f970fafd2edfdc7f262caff9bc02fe2f0299b17c6e51931d93eb30343a8712deb7b73f0ceab5b2a1c398fa9c34a6957651a06510b8d9fef78199a"),
    m("GNxdLCoP/versions/lEzy1tST/cullleaves-fabric-4.1.2%2B26.4.jar", 99187, "9cbb008ae59bbec2d0be38c70e75294e7d8cf98b33010935efe106d18aba0e91b8612ec35abe41c32b64fc2969421211268f3d6f460a3b1c74c69dcb72175824"),
    m("eXts2L7r/versions/JQNA7QrS/placeholder-api-3.3.0%2B26.4.jar", 256414, "092b762b504baa51fa16a570571614574a496f689a6b7843b8081a41f558218d33b2ac9b0b46a8d281caa7040643b1d1899c796e6cb058055c50db00cfb83400"),
    m("LQ3K71Q1/versions/OmooUgIq/dynamic-fps-3.11.11%2Bminecraft-26.4.0-fabric.jar", 189539, "6939aea85bd6d643737c1b301359e8db23e561f8d76e225ff3e7d5673cbdcf52d5c6e16c9866a516203eef77685aed28d19ac172cab640022ab3bad017ce640c"),
    m("fQEb0iXm/versions/2nI9XGAq/krypton-0.3.3.jar", 273221, "bc716c934419c7aef55d5d421332cfa7714f371d56ccbf99924f7448e2c2948d43c959e2eb4fb76d4f1adea3e6838e46090f2ef0d5e32af7fddce16b8359c45f"),
    m("g96Z4WVZ/versions/Yvs8Kmgr/BadOptimizations-3.0.2-26.1-4.jar", 75769, "717e0f5c2ff2cad37a796c08e3907e47ffb0ee936570bab5999a8b24e12c44323d00281c6070c0f363ebcdebd71627549fe80cf148e803669c78626409a30dc0"),
    m("QwxR6Gcd/versions/W6ExzkPe/debugify-26.4.0.0.jar", 348709, "541a857a7c30effc2cede839c8ddea2162b5140bf4e58c866c88400767c344314b5abad60ea050d0f6e7969bae66a07734f55b4125c40685fc170603f0c4e04f"),
    m("aC3cM3Vq/versions/pzdze2tj/MouseTweaks-fabric-mc26.4-2.32.jar", 75034, "477d3fe9589d2fee884d52fb074ec4371792f96fbf0441a044afe1dbfe1379f8504f48bcd85bc5add62042819b5a7fe63c8a7b86ab786abdadbdee6b13dac3d9"),
    m("Wnxd13zP/versions/4RNo5eMU/Clumps-fabric-26.4-26.4.1.jar", 21558, "de5b834d86584d42c9b31410c845fef828ad29991cf19617a4d713a64640e0e87a416a6ff15cbfee09409cb63fa403ac82fdaa16198ce201195bafa08652347d"),
    m("YL57xq9U/versions/ZPKMScvh/iris-fabric-1.12.4%2Bmc26.4.jar", 3346045, "fa6d570ea23344e18ae9411fa6d15a6bd5271dead1a246ea6a65160555b399d05da444d4ee44a3f2eb1a08af4f327e38c621c57247b296deda3ed36ff7619cae"),
    # Not yet for 26.4: FastQuit, AppleSkin, BetterF3, Blend Frames. Left out for now: ScalableLux (alpha for 26.4)
    # and Super Resolution (alpha, Vulkan build); the Ember Client mod is built for 26.2 only.
    # More mods (Dec 15): Fast IP Ping, Better Block Entities (faster chests and signs), Entity Texture Features
    # and Chat Heads. Not yet for 26.4: Language Reload, Cubes Without Borders, Continuity, BetterGrassify.
    m("9mtu0sUO/versions/fTWRbnZz/fast-ip-ping-v1.0.13-mc26.4.jar", 11313, "97052880674d994fff2ae94e1b9066215822fc7bd81c1d4ec19c2fac63886a78c3b851f053f795a943f9333e6a42564c8f3168d3f4f6ddc32b4b7cf92c09d10d"),
    m("ONZm0H7Y/versions/nbakCsaz/bbe-fabric-1.4.1%2Bmc26.4.jar", 207969, "522129eae30d7c5b3be1b6ca3e32b9bb50c19a6c2e2fc5ab216e985790b11bf372942512cd575b40815fef64d1fd9f183a256c3adf2195cecdcdea0b5192ac72"),
    m("BVzZfTc1/versions/qAMhn3ui/entity_texture_features-7.2.9-26.4-fabric.jar", 813289, "eeef5e8459e60e1002910b7708e7df11c9a90ea3410ef96cc26372e0f485816caa9673f598f3241f48d4e8ddc9541675b0a32d571502ddd3d6bd73b3d6b8fab2"),
    m("Wb5oqrBJ/versions/yJAlTDN6/chat_heads-1.3.4-fabric-26.4.jar", 99387, "27b23217ed6b7c9caec0c46f17235bd2e4d2c14d51f70c60785dc4ab3cb111028822114868dca23b2ec30ff1368399522139a74d76ce4c57e4430b2f0a83b664"),
]

MODS_1_21_11 = [
    m("P7dR8mSH/versions/aBAd8A8F/fabric-api-0.141.7%2B1.21.11.jar", 2426111, "23758d496268e905b228311dd61fe1c5409323f5ae703d618bce47f50553d1bd882aec218a831079ebf98702646a5f1e12a2c50746a6a1e04c0ddccd8f267487"),
    m("AANobbMI/versions/YDluZZCl/sodium-fabric-0.8.15%2Bmc1.21.11.jar", 1915377, "3b1b7f8616e65abeff433f7f104b58aa23ae8dc600452bbf44fc31fa384732a5d006df332dfb9784cf2a2eac220fc48ebc7547c023ad564f404a034b4b20fdb5"),
    m("gvQqBUqZ/versions/Ow7wA0kG/lithium-fabric-0.21.4%2Bmc1.21.11.jar", 900462, "f14a5c3d2fad786347ca25083f902139694f618b7c103947f2fd067a7c5ee88a63e1ef8926f7d693ea79ed7d00f57317bae77ef9c2d630bf5ed01ac97a752b94"),
    m("uXXizFIs/versions/Ii0gP3D8/ferritecore-8.2.0-fabric.jar", 80138, "3210926a82eb32efd9bcebabe2f6c053daf5c4337eebc6d5bacba96d283510afbde646e7e195751de795ec70a2ea44fef77cb54bf22c8e57bb832d6217418869"),
    m("5ZwdcRci/versions/H6kGSQ5g/ImmediatelyFast-Fabric-1.14.4%2B1.21.11.jar", 310833, "d8e22ec825a94e10aed6d2b3da258eed2517b86f67c8ef1f5a8cb014ca96227c6d52223c33e39dafefc0ecd3223d87fd13348a9ea8286c1271d3de952586cf27"),
    m("NNAgCjsB/versions/TEVSrwME/entityculling-fabric-1.12.3-mc1.21.11.jar", 1546562, "9a69ae25c533997be328954819393c58ec33682f9d3d0eae5fe006753542e1708e8146298a800170a27c128444d434479e5d97963be66fee30131ed47e04dbdf"),
    m("mOgUt4GM/versions/cLkYaVuL/modmenu-17.0.1.jar", 960882, "cb68cc39c8da66d05a1d2054a0e7b62144881e0cdb5fd681bc4f337b1313fafac394246f4e0aa0c4b6343db9e9750250a00c1bb72689b762da685ce1ccfee51f"),
    m("eXts2L7r/versions/qxjzQ9xY/placeholder-api-2.8.2%2B1.21.10.jar", 268662, "507ab10b7938dcd14d33121b8462649bdbe575cef248e917dfdf7566078ab5d0195ca1add95eae4863de3f652eb56db0a8669a67d5b5344e094d086f9dab5a08"),
    # The same extras as 26.2 Max, in their 1.21.11 builds: Sodium Extra, Reese's Sodium Options, MidnightLib,
    # Cull Leaves, Dynamic FPS, Krypton, BadOptimizations, ScalableLux, Cloth Config, FastQuit, Debugify,
    # AppleSkin, Mouse Tweaks, Clumps, BetterF3, Iris (shaders start off), Super Resolution and Blend Frames.
    m("PtjYWJkn/versions/FHJKuXxl/sodium-extra-fabric-0.9.6%2Bmc1.21.11.jar", 487570, "71ab2ff88c5dfcd1908cdda802f4e84c9e5c82187a14c3fc3f8a9841eea80053a68e4e10d142144780198c3c0cfce8872bd64de295ad3d5dde08e068661b6ae3"),
    m("Bh37bMuy/versions/plO4qIIS/reeses-sodium-options-fabric-2.2.9%2Bmc1.21.11.jar", 266268, "b69b806e9936857ec4f032edfdfa35c6f6d38c631aa89dc29571eab370af723c0cea2f591d9906b832325613e5950db16b0b6ec9ffec4767743dd7236b270c12"),
    m("codAaoxh/versions/haUFhRWi/midnightlib-fabric-1.10.1%2B1.21.11.jar", 65675, "144ca2be73ade29301a077349c6290070c31dbbdf91af66653fa83b8ffc268d948e5fdb42c68fb4aa3ecdaa4294d7c0cbabcb30d44b482573f93b0f076a2a611"),
    m("GNxdLCoP/versions/yrL6pwHZ/cullleaves-fabric-4.1.1.1%2B1.21.11.jar", 92537, "5d9116d59be0d002bf83db26a66abc5d153f74db85806543996217f961c6238e44555bf360ff10f517a3c9e4a276d63e01cf1100fcc7bda52d1c87422fc8c86e"),
    m("LQ3K71Q1/versions/Fab7e5Th/dynamic-fps-3.11.6%2Bminecraft-1.21.11-fabric.jar", 219961, "c45652252e2176cb8e2c44dfd9032c617135a100dcf161b9e6e6717803c14d1359d0f940fa10dc1aa6ad80669983f4b9c5636c0c2953d3314e06f893f0cdc736"),
    m("fQEb0iXm/versions/O9LmWYR7/krypton-0.2.10.jar", 270195, "4dcd7228d1890ddfc78c99ff284b45f9cf40aae77ef6359308e26d06fa0d938365255696af4cc12d524c46c4886cdcd19268c165a2bf0a2835202fe857da5cab"),
    m("g96Z4WVZ/versions/v0MMPMmh/BadOptimizations-3.0.1-1.21.10-11.jar", 130191, "e1161262f2e71f5c0a951fc9a95c72e960710f59ae89f5732351a7268fd83ac8315a5448241852fcbd2796e114a9b21473e72e72b6e94a98fe7d5262cd09d02b"),
    m("Ps1zyz6x/versions/PV9KcrYQ/ScalableLux-0.1.6%2Bfabric.c25518a-all.jar", 182846, "729515c1e75cf8d9cd704f12b3487ddb9664cf9928e7b85b12289c8fbbc7ed82d0211e1851375cbd5b385820b4fedbc3f617038fff5e30b302047b0937042ae7"),
    m("9s6osm5g/versions/H5PKdRcX/cloth-config-21.11.169-fabric.jar", 1149266, "c3be6c1c8a94c69a888b5694e88dfece1e4512944bc32b7ca03f9ff0dbff056c52794598348b661064e68443e973647db76536431c11322a9d66875105ae4d0d"),
    m("x1hIzbuY/versions/ip2tVKLp/fastquit-3.1.3%2Bmc1.21.11.jar", 61123, "29f080e82b58833cc2bb6af677c7b49825dbfeee8340d6952aadacbf83a3f5cdb71e2d1145b0e60f7454274577930c3600f3fe8a6f95cb5a423fa6f80d409a01"),
    m("QwxR6Gcd/versions/eY6cliLn/debugify-1.21.11%2B1.2.jar", 379984, "763d64b7ae392e19384fbc5d70cfd48f6444d49ef38a43174c98406e741b305eff0bbe35652364b68a4ae489dfb376f919e9c963117633261bcd18a7f214ff74"),
    m("EsAfCjCV/versions/59ti1rvg/appleskin-fabric-mc1.21.11-3.0.8.jar", 180107, "d32206cb8d6fac7f0b579f7269203135777283e1639ccb68f8605e9f5469b5b54305fd36ba82c64b48b89ae4f1a38501bfb5827284520c3ec622d95edcfa34de"),
    m("aC3cM3Vq/versions/i1duwnJl/MouseTweaks-fabric-mc1.21.11-2.30.jar", 75618, "bc2202d067f997a191d6e435d326e12cc5756b72c076e0e342e9f3119dbeb29de7b77fac62d8b48a60e657c79e35bc7e248df969d43f9b5e53492f7890fc2b9c"),
    m("Wnxd13zP/versions/OgBE8Rz4/Clumps-fabric-1.21.11-29.0.0.1.jar", 20355, "3cff3cd2d600a6d84030b38ce6244143d13774d5287627bb7312adae5edc7ae2d9151a2c9c39a00681c354d549b0a62ac48c0077ba586cc10c00d32f39e87f18"),
    m("8shC1gFX/versions/Qw1nhj7u/BetterF3-17.0.0-Fabric-1.21.11.jar", 1714229, "5f9f2c7129508a3e27c8f275eb514d53451ba19ffb90aa23c256253c84585a21b4624b24cd51ed3ee28cc1f02fc5fe8bcdbeb48033a6e910f15653c4455b4c50"),
    m("YL57xq9U/versions/ka9PDlsN/iris-fabric-1.10.8%2Bmc1.21.11.jar", 2807718, "f0cad4b6af593b6fc25738c4ef5a2b346125f9693d25a0d486858e54798d2ea87b24d1497e1bb4391729d7d9e490f42771f7fb468d4e1420e372d8643f9e2055"),
    m("Hf3Qz2H3/versions/3y13hYHu/super_resolution-fabric-1.21.11-0.9.3-alpha.2%2Bopengl.jar", 33831355, "34670cf316db3bcb56760dbe1c5a28723feb4fd1975632c79e0cc9c7d7b6a24a48544acf74ba027fca9c17a699886715070e773bf2a5e36f24d951c83b5569cb"),
    m("SobovMmh/versions/6SNBJEfx/blend-frames-fabric-1.21.11-1.7.4.jar", 42302, "1399c221a664850f077511547ad5f21ca2e1316b6c8b89d6e6ac416d7dc92f127126c8c6e7e7b82a6d637303587f3165d0591482bdac362c062ca93eebf4d4b1"),
    # More mods (Dec 15): Language Reload, Fast IP Ping, Cubes Without Borders, Better Block Entities,
    # Continuity, Entity Texture Features, Chat Heads and BetterGrassify.
    m("uLbm7CG6/versions/rJRsdV10/language-reload-1.7.7%2B1.21.11.jar", 77177, "9524eac303b875382fabba4ae15e70408c668daa3ed9ffbee2a538b57c55e890a178d36899cfc369c20c8f19a7aaa6b07b8f5dd83f346ed5e78122bcb3b20198"),
    m("9mtu0sUO/versions/dYg9oNId/fast-ip-ping-v1.0.13-mc1.21.11-fabric.jar", 10204, "f0d0478a6446ed9014518f392b2ff37cbdf7335c66c17fdeca5e2f0b85df7c042c648cfd2fe0eec609866cb393a754100f03712b49eb5190b07536f5ebf98438"),
    m("ETlrkaYF/versions/AUqG5Vea/cwb-5.0.0%2B1.21.11.fabric.jar", 88896, "c01ee1b7682862968a6e075e6858828876ffa1566243cfbf1838bf0d7d2b5b9468f93a26f1d4fb1335b9cac7ddece50257f823764cb1e13461f33790e9c424f8"),
    m("ONZm0H7Y/versions/VTUyYQyY/bbe-fabric-1.3.4%2Bmc1.21.11.jar", 243720, "1c8a513af8d9694cf9c41765cb8359aa3680ba9a1b8806d99c472ae325597db2c493a0389e602e3cf07b33c938b35012192504d5775c9cd3f308ab8c16376280"),
    m("1IjD5062/versions/mX1iknM1/continuity-3.0.1-beta.1%2B1.21.11.jar", 997125, "b092e95668bf5e32d531842d920e99f865213eaf3e7c26759b51e5a95ef2702c2c0485bba6d8adf4543e8d71680d5a05fad68e94159e8e507033b516b736eb60"),
    m("BVzZfTc1/versions/H0iZ5f6d/entity_texture_features-7.2.9-1.21.11-fabric.jar", 819573, "8e155d9cda84024005f4474838272e3b82b2dc00960d92ed611bffa87188d6dcc934bdb0a8176d1f644da330343922a0facde7760faa4304b829e4aa66c11ef8"),
    m("Wb5oqrBJ/versions/ZnrVIaYy/chat_heads-1.3.3-fabric-1.21.11.jar", 100208, "0bab93319a3fae20199642f29028c6dfbe14c60b478a92fb2c799693e006eff45c9529bdca385e295569943b16332137f26edf2653bb900c17f605d82bfaa31a"),
    m("m5T5xmUy/versions/kCu7aUmj/BetterGrassify-1.8.7%2Bfabric.1.21.11.jar", 88975, "0ad59c792499457fce7b4c992af4b9595e1a142a2b5278b4497737c3b5ac0a93a48a2b081f729320f10d96a27f2c7a998c7991fa1e5f2d99d697973f4d625816"),
]

MODS_1_8_9 = [
    m("NNAgCjsB/versions/1.5.0-forge-1.8.9/entityculling-forge-mc1.8.9-1.5.0.jar", 3659166, "af587b299cdf0ac1cc2892fd2e52c715d36c9ecffddd1f7ce71426fc988eccc54eda70b6f66b114813ff521fcdd1e3e871f559139d23c3a1b87c11d5f795a931"),
    m("YknNc5nN/versions/iNjGeSxM/PolyPatcher-1.8.9-forge-1.10.4.jar", 27193108, "dc4979fce67d4e1c18143bb369ef0f597438a925baa47cea30aebb027b813a2520fe16e58f6eb4a55e80a8d22bfab86f100009e9a2b35fdd9d219564e300d0b4"),
    # Lowers FPS and CPU use while the game is in the background (CC BY-NC-ND, shared unchanged).
    m("Vnjlu1sC/versions/mw52MRe6/IdleTweaks-1.0.5.jar", 1124138, "a860161f1b727385b2e0d2e16ce0ba7c2c164345aefc5f6f82280213b0c1b0ed5d5832c1c7ee4996d983f0f61464f1c7c100855a587da54227f6778a0b307398"),
    # Lifts the title screen and menus from 30 or 60 FPS to 120 (CC0).
    m("eACKl8af/versions/HkqCFYx4/MenuFPSUnlocker-Forge-1.1.0.jar", 1071660, "bd6511e13bad023e3711dc5b909a0bf619e7c9eeced9024a2ddfa7c09eefe482d4298777bf48b26c1ac3473a2cf573313580c67c954c00ec885fe1213d81c555"),
    # Fixes the slow or endless "pinging" in the multiplayer server list (Unlicense).
    m("TdLuRq7y/versions/rDs3N6GK/serverlistbufferfixer-1.0.1.jar", 986621, "6430a6f15b695bb79ff7edfd3c34303b82be82bc697b542c89f703bdc498a444658fb3a59adadfd815e2c1b64cc6c06fc154111cb314e75de2df03801c42beba"),
    # Lets you close the game while Forge is still loading (LGPL).
    m("uhBpdFWZ/versions/VIjIWe6z/QuickQuit-1.0.1.jar", 1027670, "cf648b7f48364a79ec1086bb6fe9e35a8b6c00232b9b9a4551d85c59344af5e0a8fbafbb2489b4df7fa1b00e1185a2f1bc557e584dfbac6a6ccdd192124e23f1"),
]

# Video settings. Unknown keys are ignored by the game, so the modern set is shared.
# Max quality where it costs little FPS on an RX 7600 XT: fancy graphics, all
# particles, 4x mipmaps, smooth lighting, 24 chunks. Fabulous graphics is left
# off (it costs a lot of FPS and clashes with Sodium); simulation stays at 12.
OPTIONS_MODERN = """renderDistance:24
simulationDistance:12
maxFps:260
enableVsync:false
graphicsMode:1
renderClouds:"true"
particles:0
mipmapLevels:4
biomeBlendRadius:2
entityDistanceScaling:1.5
ao:true
entityShadows:true
"""

OPTIONS_1_8_9 = """renderDistance:16
maxFps:260
fancyGraphics:true
enableVsync:false
particles:0
mipmapLevels:4
ao:2
useVbo:true
"""

# Mod settings the seed writes for the 26.2 Max profile. Iris starts with shaders off.
CONFIGS_26_2 = {
    "iris.properties": "enableShaders=false\n",
}

# Fabric Loader for every Fabric profile. Sodium Extra, Blend Frames and Lithium for 26.4 need 0.20.1 or later.
# The launcher moves existing profiles up to this version too (see Application.cpp, EmberFabricLoader).
FABRIC_LOADER = "0.20.1"

PROFILES = [
    # folder, display name, components, mods, extra jars, options, max MB, min MB, JVM args, config files
    ("Ember-26.2-Max", "Ember 26.2 (Max)",
     [("net.minecraft", "26.2"), ("net.fabricmc.fabric-loader", FABRIC_LOADER)],
     MODS_26_2, [HUD_JAR], OPTIONS_MODERN, 6144, 2048, "-XX:+UseZGC", CONFIGS_26_2),
    ("Ember-26.4", "Ember 26.4",
     [("net.minecraft", "26.4"), ("net.fabricmc.fabric-loader", FABRIC_LOADER)],
     MODS_26_4, [HUD_JAR_26_4] if HUD_JAR_26_4 else [], OPTIONS_MODERN, 6144, 2048, "-XX:+UseZGC", CONFIGS_26_2),
    ("Ember-1.21.11", "Ember 1.21.11",
     [("net.minecraft", "1.21.11"), ("net.fabricmc.fabric-loader", FABRIC_LOADER)],
     MODS_1_21_11, [HUD_JAR_1_21_11] if HUD_JAR_1_21_11 else [], OPTIONS_MODERN, 6144, 2048, "-XX:+UseZGC -XX:+ZGenerational", CONFIGS_26_2),
    ("Ember-1.8.9-PvP", "Ember 1.8.9 PvP",
     [("net.minecraft", "1.8.9"), ("net.minecraftforge", "11.15.1.2318")],
     MODS_1_8_9, [], OPTIONS_1_8_9, 3072, 1024, "-XX:+UseG1GC", {}),
]

def fetch(url, size, sha512):
    req = urllib.request.Request(url, headers={"User-Agent": "ember-launcher-ci"})
    data = urllib.request.urlopen(req, timeout=120).read()
    got = hashlib.sha512(data).hexdigest()
    if len(data) != size or got != sha512:
        sys.exit(f"Hash or size mismatch for {url}: {len(data)} bytes, sha512 {got}")
    return data

def write(path, text_or_bytes):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    mode = "wb" if isinstance(text_or_bytes, bytes) else "w"
    with open(path, mode, **({} if mode == "wb" else {"newline": "\n", "encoding": "utf-8"})) as f:
        f.write(text_or_bytes)


# ---- Fabric compatibility check ----
# Fabric Loader refuses to start a profile when one mod "breaks" another's version or a dependency
# is missing or the wrong version. This reads every bundled jar's fabric.mod.json (and the jars nested
# inside it) and stops the build if the profile would not start, so it is caught here and not in game.
import io, re, zipfile

SKIP_DEPS = {"java", "mixinextras"}


def _parse_version(text):
    """(numbers, prerelease or None) for a semantic version; None if it isn't one."""
    text = str(text).split("+", 1)[0].strip()
    core, dash, pre = text.partition("-")
    parts = core.split(".")
    if not parts or not all(p.isdigit() for p in parts):
        return None
    return [int(p) for p in parts], (pre if dash else None)


def _cmp_pre(a, b):
    if a == b:
        return 0
    if a is None:
        return 1
    if b is None:
        return -1
    pa, pb = a.split(".") if a else [], b.split(".") if b else []
    for x, y in zip(pa, pb):
        if x == y:
            continue
        if x.isdigit() and y.isdigit():
            return -1 if int(x) < int(y) else 1
        if x.isdigit() != y.isdigit():
            return -1 if x.isdigit() else 1
        return -1 if x < y else 1
    return (len(pa) > len(pb)) - (len(pa) < len(pb))


def _cmp(a, b):
    na, nb = a[0], b[0]
    for i in range(max(len(na), len(nb))):
        x = na[i] if i < len(na) else 0
        y = nb[i] if i < len(nb) else 0
        if x != y:
            return -1 if x < y else 1
    return _cmp_pre(a[1], b[1])


def _match_one(version, term):
    """True/False, or None when the term can't be read."""
    term = term.strip()
    if term in ("", "*"):
        return True
    m = re.match(r"^(>=|<=|>|<|=|~|\^)?(.*)$", term)
    op, rest = m.group(1) or "", m.group(2).strip()
    if re.search(r"\.[xX*](\.|$)", rest):
        if op not in ("", "="):
            return None
        prefix = re.split(r"\.[xX*]", rest)[0]
        pv = _parse_version(prefix)
        if pv is None:
            return None
        return version[0][:len(pv[0])] + [0] * max(0, len(pv[0]) - len(version[0])) == pv[0]
    want = _parse_version(rest)
    if want is None:
        return None
    c = _cmp(version, want)
    if op in ("", "="):
        return (version[0] + [0] * 3)[:max(3, len(want[0]))] == (want[0] + [0] * 3)[:max(3, len(want[0]))] \
            and _cmp_pre(version[1], want[1]) == 0
    if op == ">=":
        return c >= 0
    if op == "<=":
        return c <= 0
    if op == ">":
        return c > 0
    if op == "<":
        return c < 0
    if op == "~":
        nums = want[0] + [0]
        upper = ([nums[0], nums[1] + 1], "")
        return c >= 0 and _cmp(version, upper) < 0
    if op == "^":
        upper = ([want[0][0] + 1], "")
        return c >= 0 and _cmp(version, upper) < 0
    return None


def _matches(version_text, pred):
    """True/False, or None if either side can't be read (then nothing is reported)."""
    version = _parse_version(version_text)
    if version is None:
        return None
    preds = pred if isinstance(pred, list) else [pred]
    unknown = False
    for p in preds:
        result = True
        for term in str(p).split():
            r = _match_one(version, term)
            if r is None:
                unknown = True
                result = False
                break
            if not r:
                result = False
                break
        if result:
            return True
    return None if unknown else False


def _mods_in(jar_bytes, out, top_name):
    try:
        z = zipfile.ZipFile(io.BytesIO(jar_bytes))
        meta = json.loads(z.read("fabric.mod.json").decode("utf-8"), strict=False)
    except (KeyError, zipfile.BadZipFile, ValueError):
        return
    out.append((meta, top_name))
    for nested in meta.get("jars", []) or []:
        try:
            _mods_in(z.read(nested["file"]), out, top_name)
        except (KeyError, TypeError):
            pass


def check_fabric(profile, mc_version, loader_version, jars):
    mods = []
    for name, data in jars:
        _mods_in(data, mods, name)
    have = {"minecraft": mc_version, "fabricloader": loader_version, "fabric-loader": loader_version}
    for meta, _ in mods:
        have.setdefault(meta["id"], meta.get("version", "0"))
        for alias in meta.get("provides", []) or []:
            have.setdefault(alias, meta.get("version", "0"))
    problems = []
    for meta, jar in mods:
        mid = meta["id"]
        for dep, pred in (meta.get("depends") or {}).items():
            if dep in SKIP_DEPS:
                continue
            if dep not in have:
                problems.append(f"{mid} ({jar}) needs {dep} {pred}, which is not in the profile")
            elif _matches(have[dep], pred) is False:
                problems.append(f"{mid} ({jar}) needs {dep} {pred}, but the profile has {have[dep]}")
        for other, pred in (meta.get("breaks") or {}).items():
            if other in have and other != mid and _matches(have[other], pred) is True:
                problems.append(f"{mid} ({jar}) breaks {other} {pred}, and the profile has {have[other]}")
        for other, pred in (meta.get("conflicts") or {}).items():
            if other in have and other != mid and _matches(have[other], pred) is True:
                print(f"note: in {profile}, {mid} warns about {other} {have[other]}")
    if problems:
        sys.exit(f"The {profile} profile would not start:\n  " + "\n  ".join(problems))
    print(f"{profile}: {len(mods)} Fabric mods checked, all dependencies met")


cache = {}
for folder, name, comps, mods, extras, options, maxmem, minmem, jvm, configs in PROFILES:
    inst = os.path.join(OUT, "instances", folder)
    write(os.path.join(inst, "instance.cfg"), "\n".join([
        "InstanceType=OneSix",
        f"name={name}",
        "iconKey=default",
        # Memory is left to Ember's automatic choice from the PC's RAM (maxmem/minmem are only a fallback note).
        "OverrideMemory=false",
        "OverrideJavaArgs=true",
        f"JvmArgs={jvm}",
        "",
    ]))
    write(os.path.join(inst, "mmc-pack.json"), json.dumps({
        "components": [{"uid": u, "version": v, **({"important": True} if u == "net.minecraft" else {})}
                       for u, v in comps],
        "formatVersion": 1,
    }, indent=4) + "\n")
    write(os.path.join(inst, "minecraft", "options.txt"), options)
    for cfgname, text in configs.items():
        write(os.path.join(inst, "minecraft", "config", cfgname), text)
    for url, size, sha512 in mods:
        if url not in cache:
            cache[url] = fetch(url, size, sha512)
            print("ok", url)
        fn = urllib.request.url2pathname(url.rsplit("/", 1)[1])
        write(os.path.join(inst, "minecraft", "mods", fn), cache[url])
    jars = [(urllib.request.url2pathname(url.rsplit("/", 1)[1]), cache[url]) for url, _, _ in mods]
    for jar in extras:
        with open(jar, "rb") as f:
            data = f.read()
        write(os.path.join(inst, "minecraft", "mods", os.path.basename(jar)), data)
        jars.append((os.path.basename(jar), data))
    versions = dict(comps)
    if "net.fabricmc.fabric-loader" in versions:
        check_fabric(name, versions["net.minecraft"], versions["net.fabricmc.fabric-loader"], jars)
write(os.path.join(OUT, "emberlauncher.cfg"), "\n".join([
    "AutomaticJavaDownload=true",
    "AutomaticJavaSwitch=true",
    "UserAskedAboutAutomaticJavaDownload=true",
    "SelectedInstance=Ember-26.2-Max",
    "ApplicationTheme=ember",
    "IconTheme=flat_white",
    "EmberLookVersion=1",
    "",
]))
print("seed ready in", OUT)
