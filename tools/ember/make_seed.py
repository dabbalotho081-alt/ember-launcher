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
    # Iris: shader support that works with Sodium. Shaders start off; the launcher's Shaders window
    # downloads a pack from Modrinth when you pick one and turns it on.
    m("YL57xq9U/versions/gxZWWnKH/iris-fabric-1.11.4%2Bmc26.2.jar", 2821616, "dee955580976aebc92373f5c2d88398ad1019b043c6254a41fe7ab8a6ca3a5ff29d58df2b22ec43a31198beb769e814658eef06fbf980066a2e2c216eeafd32a"),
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
]

MODS_1_8_9 = [
    m("NNAgCjsB/versions/1.5.0-forge-1.8.9/entityculling-forge-mc1.8.9-1.5.0.jar", 3659166, "af587b299cdf0ac1cc2892fd2e52c715d36c9ecffddd1f7ce71426fc988eccc54eda70b6f66b114813ff521fcdd1e3e871f559139d23c3a1b87c11d5f795a931"),
    m("YknNc5nN/versions/iNjGeSxM/PolyPatcher-1.8.9-forge-1.10.4.jar", 27193108, "dc4979fce67d4e1c18143bb369ef0f597438a925baa47cea30aebb027b813a2520fe16e58f6eb4a55e80a8d22bfab86f100009e9a2b35fdd9d219564e300d0b4"),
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
     MODS_26_4, [], OPTIONS_MODERN, 6144, 2048, "-XX:+UseZGC", CONFIGS_26_2),
    ("Ember-1.21.11", "Ember 1.21.11",
     [("net.minecraft", "1.21.11"), ("net.fabricmc.fabric-loader", FABRIC_LOADER)],
     MODS_1_21_11, [], OPTIONS_MODERN, 6144, 2048, "-XX:+UseZGC -XX:+ZGenerational", {}),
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
    for jar in extras:
        with open(jar, "rb") as f:
            write(os.path.join(inst, "minecraft", "mods", os.path.basename(jar)), f.read())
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
