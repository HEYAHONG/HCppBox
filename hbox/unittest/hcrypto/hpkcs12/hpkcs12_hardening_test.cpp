/*
 * hbox 单元测试
 * PKCS#12/PKCS#8解析健壮性测试。
 */
#include <initializer_list>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "hbox.h"

static const char pkcs8_keylength_mismatch[]=
    "3081a6306206092a864886f70d01050d3055303406092a864886f70d01050c30270410000102030405060708090a0b0c"
    "0d0e0f02020800020110300c06082a864886f70d02090500301d060960864801650304012a0410101112131415161718"
    "191a1b1c1d1e1f04406481597b3a281d190f569681b1aec41d039d0e47e41d879c3a37a615835c7b1c7142ec81e364b3"
    "b00fa4376e4ae0042fc5d289e2cf5d1d7d0a4e0ce6b78ef94e"
;
static const size_t pkcs8_keylength_mismatch_length=169;
static const char pkcs8_keylength_plain[]=
    "302e020100300506032b657004220420fcb49b2f6225c425aa46a86167c508393650ded2aeb62719a9c953a7934dcb5a"
;
static const size_t pkcs8_keylength_plain_length=48;

static const char empty_p12_hex[]=
    "308206af0201033082066506092a864886f70d010701a0820656048206523082064e3082030a06092a864886f70d0107"
    "06a08202fb308202f7020100308202f006092a864886f70d010701305f06092a864886f70d01050d3052303106092a86"
    "4886f70d01050c302404106c1d6adb1f7efba9c2e00c8736b5ba3302020800300c06082a864886f70d02090500301d06"
    "0960864801650304012a041095a475e37bb52e88ee07216ec8d4817c8082028064a59490fc64a44af5cecb2cab9be02a"
    "23d8bf3ff9f4d294ae1d08a558d873f4e282a8d60a96129fa355fe096e08c5c788bb1655e82009dc89acfb8b29530c99"
    "23065671f9171c3a5bfc423d2896fbe98ac1e8edbb85f105ec39125634138c665d1ccbb117fe72a719180c713e36a0da"
    "1027ea32b4ce1e8ed4e324e984b22b8c0eb6122f8660f64803a99d0479ed94b4bca3d76ea8162bc87165f9c35c515156"
    "6812315790ecb25b1c3c89a43ecebae0e69265c6c430c677e47edb84dece71a269c9303a3a44e20d9ef9f754069f0039"
    "980c42ab3e17a89ed8623014b9e2dba186928871a935a3cfa985d3469078b9c37b8d8cec486f93b8566f83bb482ce53d"
    "67c2935975e36febd8cf62ac0d5a494b70d8556e4c1ec91ac9445c909f2f3a979a23fc3b5c5fb0c99a163488ab095ce4"
    "0aede4e749ed5fbb59f06fd81977453137eeb57abd9df52ba9df4dd2c9de52220190e45dd80d57f18af385162b53bbd9"
    "058a4414985f2fe25b7094ba889c43b435390381e9ae2fc3505e65b9822617e2ad1698bca4c0e3f485638d6c71ceb23d"
    "79d7575c968119edb253d03a81b6e55a25948275045086874b6b3080ed8f0336e3e039d731f130abed2d97c984d261eb"
    "09e1f58e8a5443f867f7d96d55a40d6826d0a1447658965cf6891518ba321c96f6e075bb618facc90e3153f703998e61"
    "a9f942de4bb18ae215455698dff208bd268f421f9b2a02ee8358d7ca6aa3c0f6d2d0a4ccd03108e9c8bb46926726f547"
    "13f98c34b72cbb38eff13eb6a7589b76d23a15a291498c69f0ca9de22b427a0ce000faada2d01e8faec8774dc48c033e"
    "d77d264ac96682052f293443e662e902f3512ae96341e260f75b0e1c13cf2c1dae9284f56887a9370e24195287e50650"
    "3082033c06092a864886f70d010701a082032d048203293082032530820321060b2a864886f70d010c0a0102a08202e9"
    "308202e5305f06092a864886f70d01050d3052303106092a864886f70d01050c30240410fbf772c69c872411617cfccb"
    "c32b484302020800300c06082a864886f70d02090500301d060960864801650304012a041044b7bfc746e77dfab1c77b"
    "b92e5cdc5804820280e30b5c8b3b855c4aa00b8ba0073cd92f9e85976dca0990d2b8bcb27c67faf98b90e8ababffd89f"
    "a7f5d9c0a7ba86f4429f92bc6e7d7eff7eb063c202f58f33e50d7802ceaac040c8a462565b4ceea8527d26a9bc244752"
    "92cae3d3129ee8a7e747bccf14fc5763794038f4264e92f1ac648bc6637d81ac0a6861fd4cb221c582c37eb485cf56fd"
    "d31797bcbd72fb98d0a2680fe254e42dd59862246a9fa392a23748edd76b7dcb9d3d33ab2be401473085c49efb39f3ad"
    "d636c5b5f7db5b050d8ae43e0fefe89b8bef067ab2ad8ec94111afbe673b46598d192e07ff5a196b7636c5dd17394a67"
    "e897bd80e8d12a5ceb166ab6c8f8d4a204ea608cf09d7decb0d4f453acbd1cfe1d89a15d027def28243a657aedc311ce"
    "f18c1049fc89f88e90b2f33434c73faaf686f47eefd295e34316ae843fe712ccf0ecb68cd48d1bc21fa7dacb8fa61317"
    "e677b2eb89b6f35354025eb80fc2fe635f89c000ce135ef5612fe35f2d676a6c2071975c5c2a5b14a63ef848ba482c54"
    "8b9119ab7ee51dbd8214c38652ef77d61f8a11758c3b06328175ae2f0e648f4abeca0463d0f8a766ecc391e04a0f4a64"
    "33613be6835a07925f33fc69da8aa6cb7a18556a053907aabba9fd127d857aa49194b14fd09e2d5e66aeac1690e2bce5"
    "af714a0f8d87b31f7deace31ea287b1bc5af7625452e7385f2c150f1f813e499846ab9a4c2c4bdcb5506e418079ef897"
    "771fcc90a45d624f6e0f138b3e837cc7faf36c97f80563c1bb98cc5979c3aa08aa3d22dcffe97b3890bc50de7acb1b02"
    "696b8ee180b6601ad383214a59b27cc0113724c660792facddfc19bd75347367ade19413e2c29d275e71169feb19edd0"
    "a1124bdd3a2c207427b91a07b462245bf1ccd4ac1fd8a60d453125302306092a864886f70d010915311604144159e0e6"
    "e967dfe345eef4f372e920473558bec130413031300d06096086480165030402010500042051e9898ed8893a3152a6d0"
    "c83c204620d8c88e0f0dd922705c1b6cb6212b687a040820a670a137771c7f02020800"
;
static const size_t empty_p12_hex_length=1715;

/* OpenSSL生成的PKCS#12样本,密码为"testpass",MAC分别使用sha384与sha512。 */
static const char mac_sha384_p12_hex[]=
    "308204850201033082042b06092a864886f70d010701a082041c04820418308204143082029a06092a864886f70d0107"
    "06a082028b308202870201003082028006092a864886f70d010701305f06092a864886f70d01050d3052303106092a86"
    "4886f70d01050c302404108eedb9558bd564ee8ce862749e1d338c02020800300c06082a864886f70d02090500301d06"
    "0960864801650304012a041060f419b0a5fcb2a3e09673572c47ba5f808202102910002d5527456552696f34c0582c4f"
    "d9cd113939294ad634c1da89ace3c17e8b0be5064472dd4a4fb004424c40f9106bc04d00fd4d5949b92e001b3779b6c7"
    "ce521be53ad6597ac69093dd0c451a81890a58f41773afdc64d5ffaed9724e3811ab4758e68d5f20cb5ee912eb1f4c40"
    "66f084a564ae675e829731db5f90d465fd2840404f8091f64d7e27d2111d5453a6e765f2ccccdc10a383d8ef631daea1"
    "d646290d460beb2b4bf393b38e5f7df723134fbaa2c2a3eb984482c1f8ff5835c4ca80cc95713b6e8ab3846491abb7f1"
    "3a50cef9daa67318ae97ba1475fdba1cd120ce4d360cb92278f3e76075ef5d5cd2cb43165cbfe21f10cbed8c48b3e217"
    "a637bb373b5fb8b324392e8b0079d153f93558b357e86d432c48853adee161eb0031233634d2373ecdd77bd4a587378c"
    "9cb7687c6d6b239958590f07a95081c0604c8a83f4ea23c53c3b4f59c7aa9e7a4d921e734fc681d1b077230e45bbde73"
    "d07a68530a59ff8bcb110ed39ed9a4d9106de2bf9fc381df42a8345620c90f1beda3cd89f2b36f4f060f08ec13064f3c"
    "0dbf1cce1cf41f67bb5cb872857ca055058a0169affc983bb51ef30132bbc677991560843553dd553626f5be3bd524d5"
    "b2f2265cee90258449cb0f7adfe64a3724bbbc21cb8d18cf6ff5afc1b39db28f3e82c98fe62f1686b92f71af4ceae80a"
    "ad0e1ddcda3f6e88650b525ee1cf92b7e79bd146114fa765a822928df0b912e63082017206092a864886f70d010701a0"
    "8201630482015f3082015b30820157060b2a864886f70d010c0a0102a081f73081f4305f06092a864886f70d01050d30"
    "52303106092a864886f70d01050c30240410c684ea7d8e896ab2fcfcb538c3dd3bbf02020800300c06082a864886f70d"
    "02090500301d060960864801650304012a0410241698e629ea0c39c7d617777984d3c7048190cb708039d5ceca597f93"
    "3ac8cd42029f9a39c8ea716a2f442484920a5880e068158fcfaa04e40991fbdc2c662db80ce72605bce1143d55567f6e"
    "497d1f16f9b6dfb39fec14eaf0d66e8517ecdc5148c08e63756ad2d9001ca5a226b789cd4a12d2bedd335a9a7e2998c9"
    "3ddb645c1f85d3a088e33a64fec689371d484487abd16402461f527e66e2a82c2a2fd885de6b314e302306092a864886"
    "f70d010915311604146c39e77980d1be3c8ac4f66652610f9912342430302706092a864886f70d010914311a1e180070"
    "003100320020006d006100630020007400650073007430513041300d0609608648016503040202050004302d7ada921e"
    "de41c179810ab3649dbcaabfbd9294af2c345dc06375f8fa815bf98b76bda46f82aa06a62f83a9bbbc95ee04088252cf"
    "3c2e895f3d02020800"
;
static const size_t mac_sha384_p12_hex_length=1161;

static const char mac_sha512_p12_hex[]=
    "308204950201033082042b06092a864886f70d010701a082041c04820418308204143082029a06092a864886f70d0107"
    "06a082028b308202870201003082028006092a864886f70d010701305f06092a864886f70d01050d3052303106092a86"
    "4886f70d01050c30240410c16e50e8e1fc4e150c6634b6f597437602020800300c06082a864886f70d02090500301d06"
    "0960864801650304012a041039c81cf483276773d43aba1d929c9ae5808202103b80508b6961a3939f218fd71258b266"
    "1c0ba911985d3fc33f75727536a760deb97ca401a9c2d371479ddba80d6e58b095fba85c151f3bc55ffb5807fe402684"
    "af752ecc859873da2fc6fb71579f837e313d8b4e97773f0f7a1c8158b5ac0a240f69a6be838d3ce88b1d1bed34f7b124"
    "2afc0e299830c09786e4efd264d39dbb6e74900dd942eb428dc5d6a6b67792515cebc8c24ef41a7462e7546232d112a5"
    "985aa00d607a22623d9a3426fd047d542f17f98c845965e1d4dd7c6a34c7cc2146205989a3721eda61c71530754965fb"
    "965509764aafda89eeefc998fa488209387ec8cdf8a10fb83e44699cf5f9a6289b03d59dba4b8b75a2f91203660cdace"
    "3fee3991677a94e19f8dff5eabea02689ae333aca3aed8e1e4f0f4b739bb9c53c979961628f4b7d0f4b642c5d7de97ac"
    "65ae86b318142096d6b7129a81552f713684e1e83e41e6d637bb1e7513eacef916ea9557ce398daff04961d831f52aa4"
    "8254b71ffe3fe7793d98aa3729632ed915f7721d3fa9d2a158b3939c7b3420011243e54ed81ca622f7159db437f70557"
    "c27cc681249a05bf0c54a93a9f8a0112e15f6f98d93d6c3b54875c78ba19b016d607ab7720ca825645e6150b203b608d"
    "799bc73a93620f1c9969f27c6ebb4712af1e0580740a5a3c5a99a6f34c6787388aa06367a7c4063e1e2cd6136e581994"
    "639286d8f6d775a0b150ff1bdcc9f951f495d2caef78ab68c3bcdaa3d8042f253082017206092a864886f70d010701a0"
    "8201630482015f3082015b30820157060b2a864886f70d010c0a0102a081f73081f4305f06092a864886f70d01050d30"
    "52303106092a864886f70d01050c302404107b4d180369388bcb047d95810a16445602020800300c06082a864886f70d"
    "02090500301d060960864801650304012a041043420bfedfb7c3a2d77d937ed4771e460481907fa4bff312147d31395e"
    "349521c4dea8cc67da0708d978afc57105a4d7bd28e5d613864f419788fd5d78c50b61a7d9f558f8273e3be346a49d7b"
    "86615b11f653b960cc7f867b97f8b2dcfaa318fa7fa2dfc049ac9f0c200bf937eeb1e2299ea1cc41b91eaf4e3dd6eef7"
    "08fe06b3a2a2c397fb2d6f93dd518493625e686f075088765a343510b53431eb62eb07ad6ed6314e302306092a864886"
    "f70d010915311604146c39e77980d1be3c8ac4f66652610f9912342430302706092a864886f70d010914311a1e180070"
    "003100320020006d006100630020007400650073007430613051300d0609608648016503040203050004408c5205b645"
    "4865413a6f4df138ac34cfc5aabda33ea2d8b2338442ae98fca3a0f036d376747b13e66fd8555924c6c8c89a9258ac5a"
    "3a07d32d033fa720a5d6e204089be5f2a8403c7ed702020800"
;
static const size_t mac_sha512_p12_hex_length=1177;

/* OpenSSL生成的PBES1样本,密码为"testpass",分别为3DES与2DES。 */
static const char pbes1_3des_p12_hex[]=
    "30820634020103308205fa06092a864886f70d010701a08205eb048205e7308205e3308202c706092a864886f70d010706a08202b8308202b4020100"
    "308202ad06092a864886f70d010701301c060a2a864886f70d010c0103300e040817eb3d1abe0438fd0202080080820280ebb73fdd83d265bb7d2cb1"
    "6c413516e0460bd5705211476e94c5acc8e8aff52cb42f16ec951ad3abf963cedc3ebc3fce9b429df54ef0985abf50a37ab72e28543220028127bcc1"
    "7c33a901254decb0c1a26cb30a8b63df18250b4b320acf2bd3464b90643a82fadaae627ab4ee6ebb0b0dad590990ac7525c4d69b3810069e23fb4b8b"
    "91cd1a8a62c863da80545999b52be7dde116987abe535de5d37b294e15b5c89cc8c7f07ef92717a30d4c1c7ad43ea81c5b2db0e92874a86b0171d9e1"
    "29fecaa773d9d97d53cd9575de9de12be429d8aef04cda73ad5eca4118e7ff56f38b7a37b2ef3436ae20b61309c35712adc12edf9f63c6cd7ca0703b"
    "60a0ccc4ec33b1f01499c02e32ebc859177409308fc87081bae0a343960fcf71b2ab42fd642d5f880c0112f3b6b4ab932712f17f6d0ce82cd0aac80b"
    "110e39f7c6ebb881c595d0b112a91bab135309021e3146b661d343c455bf79b18cc9af05f8c60f5def23d3722b0a0d73345fa9b4e059908ed0a17b90"
    "d6d53c5f5d29b8e30c154db5363289caf15179629a2440f1a2272b9b7a2fe3ab43a68e4dadda8ed6d010443db43cbc5264f95bb9cbb37eecacf5eed8"
    "473abb6cfacd7b1db83b9d613d5eb4fadc0aa70a5fc367d7407e8a9a826fb4f871346dfa1d8362a858494006e4da798f9369d52b81ba203ac7e46b22"
    "b49d77f0a78bcb306f08958d61b2994be369094b5b74151b34990a70945e3b5b52c4fbda7d2f2227ff814788a7edb0c36ae16d6d5ec60dc25e9b646e"
    "9ffd540f8a5e11c9f004a11b17ee27ef5dbe0248b7e0af64338e621b32c381d003a146e298622d5868cf586b94e4b9d9f56e092430dd08deb417956b"
    "1f1d35d4554ff1b02fd6cbd5704eb7b3c1f1c857e1e1711a379bcfd1b23082031406092a864886f70d010701a082030504820301308202fd308202f9"
    "060b2a864886f70d010c0a0102a08202a6308202a2301c060a2a864886f70d010c0103300e0408d2c6a42425ba07a002020800048202802d92a0c6f7"
    "f5356cb5366af4fc761f2e00f5ad1dc89aa53fab3e0dd84747d68a8b6caf47978c5c6272463efbac80c20c71493142663a887c19925569aed116bef2"
    "5c94cad05e51831a9233eb12b001153ca3c08d820e4f585385ef8339acb3a8ec8b1b390a5af474ffbe72aded1edd0faae2c93aff2f544418741a23d4"
    "0a227971ad5489e136c61c868c18f613d3e45debe3a772ba5e0c1504bb354db8940a31508296b2e42ff2a5063a05d9be1d2b83637419b59a04baae67"
    "a862387e7237540534fe08dd56c206281a25c3f9b9ec558447cd8de79e5d98cd8d941cce4bd8bd709d0b53cc50f175be0e56a7788b44c66769bdadb8"
    "28736f4d2423af761f6a36b80b40fdf6576da1106e51ac90bc54a36de2a3e712a1d114aeef494960f5dac5e772ad2e9b2d4aa803d27b1688a3c68c77"
    "ef1f59b3009ff539457ce8d3a3a3442551729179fab63e01afabf1e8e8acbf5de2712a3486f9f896bf811bc1db16320ad9f1e2cffc58f19d5043bd9a"
    "446ed8c2d382a0ffb09c4cdaa622dcb5231cfe119148fb49863a6300f5925f34b3310b21167bd59936f8037e69b29a2a256b1f58006ddba5f924a3bd"
    "d5e17a16f6475793abbb431af3bcd12446d99f526783fa5aa47ace0eee1f32c87a011e7b1bf0926bce24836d2f78dae549dfdd70b303f658da556ef1"
    "d477d335126e6518f37637d36c9114b328a3d94ae33a78df58aae203ba3aba30127edbb97663eea77918f2214da0011cba89f04f2b7df6c0c77f9687"
    "de6d93cec2a33f019dbab9633a7b9c88a32a6fd55b6865c970349593be2d84b282f75ac1dec55c58cacc287b12a3fb0d51782a0d68c475543c428c0d"
    "43cb54c008f4c9a7db3f9ee79753935ebb673c5d63d17805e40f0f0c08756162adb7223140301906092a864886f70d010914310c1e0a007000620065"
    "00730031302306092a864886f70d01091531160414b78baa0bcfe104e79dd79f2f30a776d42899f70430313021300906052b0e03021a05000414783f"
    "e2695bb29032d6e3fc9243dfe5cf1a9ff8cc0408f4a9f6bb51bd0c8202020800"
;
static const size_t pbes1_3des_p12_hex_length=1592;

static const char pbes1_2des_p12_hex[]=
    "30820634020103308205fa06092a864886f70d010701a08205eb048205e7308205e3308202c706092a864886f70d010706a08202b8308202b4020100"
    "308202ad06092a864886f70d010701301c060a2a864886f70d010c0104300e04080c7b9f72bb5d5d9902020800808202806e5b0ebeb72657926d2272"
    "ae599920fef8e4a8da8dde2de31cdc370368edf19f1e07b2a160f9a0483f47ce8d2d880326ac9b88afcb7ff890c2ee13eb8456d38db3100a3276a857"
    "7aa7fca929ea94f20e17db2241513785b2c5409fc3018db7a55111ebdc6c0f3aa05a2ad7df552aab8447612ca24859d7ae9512ec31aaa605fead16f9"
    "f69a6bb782aa4118789e7bbc18733a5f42f18e8b4d96d1a35f6b0b2e85bb9f5eaa32ed6bc16326adc8fb68d3f5626263052c4315657a17066a0e65d8"
    "6286af8faa0b2acd658de3cb6816e046a9846f5cb6a3e7006d5653c3755f498f02fad20179250f915d71fb78090c34bd2eda6f1b500672f74f6e903b"
    "f9fcb5cc9e054cfb6c7fcbdca905be0df87f0510c6826e0430dcee14031c12f4f38ec4fd318fe82fc1ed54c43aa1218993406f6dcc4b2b873a501f07"
    "91cf690e2cc2b50083182e80e5d24b4c2729a54ea550fc84aa216f571bd7b27241a719ee04db9db1f06eb48720455796bf6349f538de336f9e8e8f01"
    "e691aeed2fd212e7a2c714f6fc2376ac2622b4cb77d4c840aecdb7ee872aa3fee69b994cd8dbd8a59f5cffb6d8394881c1e9012bc9a2c4a32416877e"
    "d5a76e14f588ce5c929357545e4b6b931350878bbf4676f90b5f35691a5683906568b63e26f6a56f32da38fc19073f4befae564c3fa75a9c482cf578"
    "7b31a80b8c55af26c32e5669beeef5123cf23dcdac680b6284fedcd310276a03cc2663a4471a4a9c8ed9476fd39b137aeebaf9fca254da7ae815b8f5"
    "84669b45c5d644801a583eb0de05107e6834d3a0190094a1f05b0ce62bc60f419b1e782da6385bf5fecec7171652f9145bfa552b2f8b1e0157290535"
    "c419c20546a6f6ace7f0269ce4bb77e75ed00cb70b76853fef569c4a683082031406092a864886f70d010701a082030504820301308202fd308202f9"
    "060b2a864886f70d010c0a0102a08202a6308202a2301c060a2a864886f70d010c0104300e0408bf33697f0618131f0202080004820280479c376a5a"
    "f3b2b55bbd10e27885a8b305140da3a6e653cc0bd548b0838144cbc83663ef873ee7e9847aed598fc68d7aabaaeb7a578366024d8fd30b79b95ae1da"
    "2b59cc6b367d40a44f22c03b611d042018468710db96f8822ed9372a4df3c232d406002de0e84b3492e63ea9f30675d4aa0b33693809e93c8c1084ca"
    "17c5311308b1111627b36990b5ca74d617731c53c93f15e72810c8a397a108e486b9ce3d59285a53fcf0bf16ed9598d5bf0ed14f23ef9b9d614cb15c"
    "76fb9983818ca7daf037a4d054e942d0828872dd64ea2d8e63ce30c027655b6f7f350d3102dc4cc5bd6d07b2c3221ae0f21c57d7414a74300716c77a"
    "31b1c11af6d40f485d5d8d43e1454be9fb3227126fa00462c78328964b9499e1ad60143faa156835d43726cee74945bda5cb8f359ee8276ac9944cb8"
    "30b6eabe8463265b4ce3b0e5f9ee7779aa593cb5e52f60ba4a30ab0dc1c6ea7d4e8e1642c439cfd5410a52ecba2112ef6c11532a3fb6125bf056cc25"
    "ac19ec0e8ec0e0f11c2ced48242dbb847beff3c1bbd0da0156207f1e64a4b9bf2f0c10e0e1f322c532ef041d805e07ea46b720b4f2f9294e5995b6bd"
    "1110c9eb9e906938c85aff80390a1c5bcc1f0ac7251709bc1d75600ff2b5c03153c113da2f4e9b1ea5a2e95f12ead9e1d149883a2aede7f97af2467d"
    "71b0ffed3e4e99aef9e6ddd31aa4c280a3c6443df2d00b7335c12b88b9f8987d9e4db4af5f2f2e9816ef47577c585d26aa4fbbdbc795473b72358236"
    "e499dd9251123673fd11a20a72cd7da7a3dba55eb1948a7a777a058547f0aa5cc6f6d6836a065f49b8cbabe3fa7948a6f6203ce00d3b3fe5c18bd986"
    "da405a7988344a1572b7b59c50b000ae93f502c2cf8f967dc7102c39d8963ef403feb43140301906092a864886f70d010914310c1e0a007000620065"
    "00730031302306092a864886f70d01091531160414b78baa0bcfe104e79dd79f2f30a776d42899f70430313021300906052b0e03021a0500041417aa"
    "69155544ef6234060e7749c4df5474cc0cea04082934dffe6e97fbe702020800"
;
static const size_t pbes1_2des_p12_hex_length=1592;

/* OpenSSL生成的PBES1样本,密码为"测试"(BMPString可表示)。 */
static const char bmp_password_p12_hex[]=
    "308204510201033082041706092a864886f70d010701a082040804820404308204003082021f06092a864886f70d010706a0"
    "8202103082020c0201003082020506092a864886f70d010701301c060a2a864886f70d010c0103300e040810b687dfa5c8f4"
    "8202020800808201d877aee26419d9b095c1dda0510fe194ae4cc3adac95f60e37897a3ae888e53d399e7570d0276fa7a4b1"
    "6d0b5d0399de153fb0e0c7f8e0c3d5ccdd89328d98330612e18cc3e27d4371b4518e23b04cd9620bab4044b1b70f55d5c87f"
    "2e89418774e022efab9f2e81048e88aed4f81d0bd4c6e8dac2053256b90813588a8b7466f6abb005fedc87675f308307a4d3"
    "0ffe215003d5b414be889db1bdd869e36f5973ca0658061c93377f48d7690e0d96ca3be51567715682cfe440d38f31408e12"
    "e54e0506a87144e8ad1b0521873d1a814adcf2faa70d83f09d4723e367be28112254d86b1bc7961d6e7dd59db4ed7b3cb3d8"
    "a93cd4f72f82119e51ab3ebf00ac82a6bafaaf2134ca132a6e638420ec1719a6cf9b6c126e5106042fef6dd9e8e9264d8442"
    "9bc3126a7b543df5618a7bcef9cc4086851c4bb3d8ab597155498121ecd6600754de868a39c08d802654f947b9470d40796c"
    "4a527b615ec040b4bded0e46acf096b225a9cd190256577566695f932c34271c68bae1b9a345ee5d78c5db98f624b22e1aee"
    "a3575e7454b2360971c479957814bc4246a8815f924bc053b1d20fc35554eb0f6deab9b80c026b67d71da8149024466a3904"
    "daecc085d2accb35c7896a6995fdc9174bfe82cbfd4feff021d991bd20f4bb308201d906092a864886f70d010701a08201ca"
    "048201c6308201c2308201be060b2a864886f70d010c0a0102a082018630820182301c060a2a864886f70d010c0103300e04"
    "083b3f29bf5ebd36b8020208000482016070866bedf02cbb2d98c9132e268945295863e867fd4f3aedabf645bc3d66034ca6"
    "f2c28895f6f0bb9335e1d2948be812c180d704793621c259c9918d751d67da64c5f0418d62a1cd3a6ffe1f397051666b2a04"
    "b00a0b1a2206cdac81f39a5c094f119042cba59010d09e83fad35a94e4699436c7a0606480ea46239f9a8f0abd099447a9f4"
    "9cfe594f4cfbbe99af4257e2662ee2f20114513b7e1e5b1c4b0c830192dc0dbb8fe64a53fd7e14a90e110fad1ae0f3eaae2a"
    "645715211a26668c6115b475a2aeb79caa04182d788be0319c34c5cdb54aaa7495e04e45384cb60b116bbc5ba34705cd4f28"
    "014fbf46ce0985d9d6311372d7107f38c19293bbfd18242a319d15040a5c0dbf2353351a4551cab1363af32449a8a9afec83"
    "7082c9d8aef1d12da95b14a0554943f28366a8215bf799be933325c3bbd4c4899e9f57a5b4ca986b88c1b01e997569695b75"
    "de1cb246bd06879564921afa177f33eb7f14703125302306092a864886f70d010915311604144afe89f5f2b4c337f25e2798"
    "4a4dc79b258faf6c30313021300906052b0e03021a050004141df4c59fb2f7db9d61f3d146bf152fe3734ca6210408a98ffa"
    "2cfdab6b4502020800"
;
static const size_t bmp_password_p12_hex_length=1109;

static bool hp_test_decode(const char *hex,size_t hex_length,std::vector<uint8_t> &out)
{
    if(strlen(hex)!=(hex_length*2))
    {
        return false;
    }
    out.resize(hex_length);
    for(size_t i=0; i<hex_length; i++)
    {
        unsigned int byte=0;
        if(sscanf(&hex[i*2],"%02x",&byte)!=1)
        {
            return false;
        }
        out[i]=(uint8_t)byte;
    }
    return true;
}

static void hp_test_push_length(std::vector<uint8_t> &out,size_t length)
{
    if(length<128)
    {
        out.push_back((uint8_t)length);
        return;
    }
    size_t bytes=0;
    size_t value=length;
    while(value>0)
    {
        value>>=8;
        bytes++;
    }
    out.push_back((uint8_t)(0x80|bytes));
    for(size_t i=0; i<bytes; i++)
    {
        out.push_back((uint8_t)(length>>(8*(bytes-1-i))));
    }
}

static std::vector<uint8_t> hp_test_tlv(uint8_t tag,const std::vector<uint8_t> &content)
{
    std::vector<uint8_t> out;
    out.push_back(tag);
    hp_test_push_length(out,content.size());
    out.insert(out.end(),content.begin(),content.end());
    return out;
}

static std::vector<uint8_t> hp_test_concat(const std::vector<uint8_t> &left,const std::vector<uint8_t> &right)
{
    std::vector<uint8_t> out=left;
    out.insert(out.end(),right.begin(),right.end());
    return out;
}

static std::vector<uint8_t> hp_test_oid(std::initializer_list<uint8_t> content)
{
    std::vector<uint8_t> value(content);
    return hp_test_tlv(0x06,value);
}

static std::vector<uint8_t> hp_test_integer(uint32_t value)
{
    std::vector<uint8_t> out;
    bool started=false;
    for(int shift=24; shift>=0; shift-=8)
    {
        uint8_t byte=(uint8_t)(value>>shift);
        if(!started && (byte==0) && (shift!=0))
        {
            continue;
        }
        started=true;
        out.push_back(byte);
    }
    if(((out.size()>0) && ((out[0]&0x80)!=0)) || out.empty())
    {
        out.insert(out.begin(),0);
    }
    return hp_test_tlv(0x02,out);
}

static std::vector<uint8_t> hp_test_pfx(size_t cert_count,bool pbmac1,bool with_key=false,bool key_after_certs=false,uint32_t mac_iterations=0,int trailing_mode=0,const std::vector<std::vector<uint8_t> > *key_payloads=nullptr,uint32_t version=3)
{
    static const std::vector<uint8_t> oid_data=hp_test_oid({0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x07,0x01});
    static const std::vector<uint8_t> oid_key_bag=hp_test_oid({0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x0C,0x0A,0x01,0x01});
    static const std::vector<uint8_t> oid_cert_bag=hp_test_oid({0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x0C,0x0A,0x01,0x03});
    static const std::vector<uint8_t> oid_x509=hp_test_oid({0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x09,0x16,0x01});
    std::vector<uint8_t> cert_der={0x30,0x03,0x02,0x01,0x00};
    std::vector<uint8_t> cert_bag=hp_test_tlv(0x30,hp_test_concat(oid_x509,hp_test_tlv(0xA0,hp_test_tlv(0x04,cert_der))));
    std::vector<uint8_t> safe_bag=hp_test_tlv(0x30,hp_test_concat(oid_cert_bag,hp_test_tlv(0xA0,cert_bag)));
    std::vector<uint8_t> key_bag=hp_test_tlv(0x30,hp_test_concat(oid_key_bag,hp_test_tlv(0xA0,cert_der)));
    std::vector<uint8_t> safe_contents_content;
    if(with_key && !key_after_certs)
    {
        safe_contents_content.insert(safe_contents_content.end(),key_bag.begin(),key_bag.end());
    }
    for(size_t i=0; i<cert_count; i++)
    {
        safe_contents_content.insert(safe_contents_content.end(),safe_bag.begin(),safe_bag.end());
    }
    if(with_key && key_after_certs)
    {
        safe_contents_content.insert(safe_contents_content.end(),key_bag.begin(),key_bag.end());
    }
    if(key_payloads!=nullptr)
    {
        for(size_t i=0; i<key_payloads->size(); i++)
        {
            std::vector<uint8_t> custom_key_bag=hp_test_tlv(0x30,hp_test_concat(oid_key_bag,hp_test_tlv(0xA0,(*key_payloads)[i])));
            safe_contents_content.insert(safe_contents_content.end(),custom_key_bag.begin(),custom_key_bag.end());
        }
    }
    if(trailing_mode==2)
    {
        safe_contents_content.push_back(0x00);
    }
    std::vector<uint8_t> safe_contents=hp_test_tlv(0x30,safe_contents_content);
    std::vector<uint8_t> content_info_content=hp_test_concat(oid_data,hp_test_tlv(0xA0,hp_test_tlv(0x04,safe_contents)));
    if(trailing_mode==3)
    {
        content_info_content.push_back(0x00);
    }
    std::vector<uint8_t> authenticated_safe_content=hp_test_tlv(0x30,content_info_content);
    if(trailing_mode==1)
    {
        authenticated_safe_content.push_back(0x00);
    }
    std::vector<uint8_t> authenticated_safe=hp_test_tlv(0x30,authenticated_safe_content);
    std::vector<uint8_t> pfx_content=hp_test_concat(hp_test_integer(version),
            hp_test_tlv(0x30,hp_test_concat(oid_data,hp_test_tlv(0xA0,hp_test_tlv(0x04,authenticated_safe)))));
    if(pbmac1)
    {
        std::vector<uint8_t> pbmac1_oid=hp_test_oid({0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x05,0x0E});
        std::vector<uint8_t> algorithm=hp_test_tlv(0x30,hp_test_concat(pbmac1_oid,hp_test_tlv(0x05,{})));
        std::vector<uint8_t> digest(32,0);
        std::vector<uint8_t> digest_info=hp_test_tlv(0x30,hp_test_concat(algorithm,hp_test_tlv(0x04,digest)));
        std::vector<uint8_t> salt={0x01,0x02,0x03,0x04,0x05,0x06,0x07,0x08};
        std::vector<uint8_t> iterations={0x08,0x00};
        std::vector<uint8_t> mac_data=hp_test_tlv(0x30,hp_test_concat(digest_info,hp_test_concat(hp_test_tlv(0x04,salt),hp_test_tlv(0x02,iterations))));
        pfx_content=hp_test_concat(pfx_content,mac_data);
    }
    else if(mac_iterations>0)
    {
        std::vector<uint8_t> sha256_oid=hp_test_oid({0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x01});
        std::vector<uint8_t> algorithm=hp_test_tlv(0x30,hp_test_concat(sha256_oid,hp_test_tlv(0x05,{})));
        std::vector<uint8_t> digest(32,0);
        std::vector<uint8_t> digest_info=hp_test_tlv(0x30,hp_test_concat(algorithm,hp_test_tlv(0x04,digest)));
        std::vector<uint8_t> salt={0x01,0x02,0x03,0x04,0x05,0x06,0x07,0x08};
        std::vector<uint8_t> mac_data=hp_test_tlv(0x30,hp_test_concat(digest_info,hp_test_concat(hp_test_tlv(0x04,salt),hp_test_integer(mac_iterations))));
        pfx_content=hp_test_concat(pfx_content,mac_data);
    }
    return hp_test_tlv(0x30,pfx_content);
}

static bool hp_test_version_check(void);
static bool hp_test_key_bag_overwrite_cleanup(void);

int hpkcs12_hardening_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    {
        std::vector<uint8_t> pfx=hp_test_pfx(16,false);
        hpkcs12_result_t result;
        hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_ERROR;
        bool parsed=hpkcs12_parse_ex(pfx.data(),pfx.size(),NULL,0,&result,&status);
        bool count_ok=parsed && (result.certificate_count==16) && (status==HPKCS12_PARSE_STATUS_OK);
        printf("hcrypto pkcs12 hardening: 16 certificates=%d status=%d\r\n",(int)count_ok,(int)status);
        hpkcs12_result_free(&result);
        ok=count_ok && ok;
    }
    {
        std::vector<uint8_t> pfx=hp_test_pfx(HPKCS12_MAX_CERTIFICATES+1,false,true);
        hpkcs12_result_t result;
        hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_OK;
        bool parsed=hpkcs12_parse_ex(pfx.data(),pfx.size(),NULL,0,&result,&status);
        bool keep=(!parsed) && (status==HPKCS12_PARSE_STATUS_TOO_MANY_CERTS)
                  && (result.certificate_count==HPKCS12_MAX_CERTIFICATES)
                  && (result.key_der!=NULL) && (result.key_length==5);
        printf("hcrypto pkcs12 hardening: overflow keep key/certs=%d status=%d\r\n",(int)keep,(int)status);
        hpkcs12_result_free(&result);
        ok=keep && ok;

        hpkcs12_result_t legacy_result;
        bool legacy=hpkcs12_parse(pfx.data(),pfx.size(),NULL,0,&legacy_result);
        bool legacy_ok=(!legacy) && (legacy_result.certificate_count==0) && (legacy_result.key_der==NULL);
        printf("hcrypto pkcs12 hardening: overflow legacy parse=%d\r\n",(int)legacy_ok);
        hpkcs12_result_free(&legacy_result);
        ok=legacy_ok && ok;
    }
    {
        std::vector<uint8_t> pfx=hp_test_pfx(HPKCS12_MAX_CERTIFICATES+1,false,true,true);
        hpkcs12_result_t result;
        hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_OK;
        bool parsed=hpkcs12_parse_ex(pfx.data(),pfx.size(),NULL,0,&result,&status);
        bool keep=(!parsed) && (status==HPKCS12_PARSE_STATUS_TOO_MANY_CERTS)
                  && (result.certificate_count==HPKCS12_MAX_CERTIFICATES)
                  && (result.key_der!=NULL) && (result.key_length==5);
        printf("hcrypto pkcs12 hardening: overflow keep trailing key=%d status=%d\r\n",(int)keep,(int)status);
        hpkcs12_result_free(&result);
        ok=keep && ok;
    }
    {
        static const uint8_t password[]="testpass";
        static const uint8_t wrong_password[]="wrongpass";
        const char *vectors[]={pbes1_3des_p12_hex,pbes1_2des_p12_hex};
        const size_t vector_lengths[]={pbes1_3des_p12_hex_length,pbes1_2des_p12_hex_length};
        for(size_t i=0; i<(sizeof(vectors)/sizeof(vectors[0])); i++)
        {
            std::vector<uint8_t> pfx;
            bool decode_ok=hp_test_decode(vectors[i],vector_lengths[i],pfx);
            hpkcs12_result_t result;
            hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_ERROR;
            bool parsed=decode_ok && hpkcs12_parse_ex(pfx.data(),pfx.size(),password,sizeof(password)-1,&result,&status);
            bool pbes1_ok=parsed && (status==HPKCS12_PARSE_STATUS_OK)
                          && (result.key_der!=NULL) && (result.key_length>0)
                          && (result.certificate_count==1) && (result.certificate_ders[0]!=NULL);
            printf("hcrypto pkcs12 hardening: PBES1 vector %u=%d status=%d\r\n",(unsigned int)i,(int)pbes1_ok,(int)status);
            hpkcs12_result_free(&result);
            status=HPKCS12_PARSE_STATUS_OK;
            bool wrong=decode_ok && (!hpkcs12_parse_ex(pfx.data(),pfx.size(),wrong_password,sizeof(wrong_password)-1,&result,&status));
            bool pbes1_wrong=wrong && (status==HPKCS12_PARSE_STATUS_ERROR);
            printf("hcrypto pkcs12 hardening: PBES1 vector %u wrong-password=%d\r\n",(unsigned int)i,(int)pbes1_wrong);
            hpkcs12_result_free(&result);
            ok=pbes1_ok && pbes1_wrong && ok;
        }
    }
    {
        static const uint8_t bmp_password[]={0xE6,0xB5,0x8B,0xE8,0xAF,0x95};
        static const uint8_t non_bmp_password[]={0xE6,0xB5,0x8B,0xE8,0xAF,0x95,0xF0,0x9F,0x98,0x80};
        std::vector<uint8_t> pfx;
        bool decode_ok=hp_test_decode(bmp_password_p12_hex,bmp_password_p12_hex_length,pfx);
        hpkcs12_result_t result;
        hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_ERROR;
        bool parsed=decode_ok && hpkcs12_parse_ex(pfx.data(),pfx.size(),bmp_password,sizeof(bmp_password),&result,&status);
        bool bmp_ok=parsed && (status==HPKCS12_PARSE_STATUS_OK)
                    && (result.key_der!=NULL) && (result.key_length>0)
                    && (result.certificate_count==1) && (result.certificate_ders[0]!=NULL);
        hpkcs12_result_free(&result);
        status=HPKCS12_PARSE_STATUS_OK;
        bool rejected=decode_ok && (!hpkcs12_parse_ex(pfx.data(),pfx.size(),non_bmp_password,sizeof(non_bmp_password),&result,&status))
                      && (status==HPKCS12_PARSE_STATUS_ERROR);
        printf("hcrypto pkcs12 hardening: BMP password=%d non-BMP reject=%d status=%d\r\n",
               (int)bmp_ok,(int)rejected,(int)status);
        hpkcs12_result_free(&result);
        ok=bmp_ok && rejected && ok;
    }
    {
        std::vector<uint8_t> pfx=hp_test_pfx(1,false,false,false,0xFFFFFFFFu);
        hpkcs12_result_t result;
        hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_OK;
        bool parsed=hpkcs12_parse_ex(pfx.data(),pfx.size(),NULL,0,&result,&status);
        bool rejected=(!parsed) && (status==HPKCS12_PARSE_STATUS_ERROR);
        printf("hcrypto pkcs12 hardening: KDF iterations overflow reject=%d\r\n",(int)rejected);
        hpkcs12_result_free(&result);
        ok=rejected && ok;
    }
    {
        std::vector<uint8_t> pfx=hp_test_pfx(1,true);
        hpkcs12_result_t result;
        hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_OK;
        bool parsed=hpkcs12_parse_ex(pfx.data(),pfx.size(),NULL,0,&result,&status);
        bool rejected=(!parsed) && (status==HPKCS12_PARSE_STATUS_ERROR);
        printf("hcrypto pkcs12 hardening: PBMAC1 malformed reject=%d status=%d\r\n",(int)rejected,(int)status);
        hpkcs12_result_free(&result);
        ok=rejected && ok;
    }
    {
        static const uint8_t password[]="testpass";
        static const uint8_t wrong_password[]="wrongpass";
        std::vector<uint8_t> pfx;
        bool decode_ok=hp_test_decode(mac_sha384_p12_hex,mac_sha384_p12_hex_length,pfx);
        hpkcs12_result_t result;
        hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_ERROR;
        bool parsed=decode_ok && hpkcs12_parse_ex(pfx.data(),pfx.size(),password,sizeof(password)-1,&result,&status);
        bool sha384_ok=parsed && (status==HPKCS12_PARSE_STATUS_OK)
                       && (result.key_der!=NULL) && (result.certificate_count==1);
        printf("hcrypto pkcs12 hardening: MAC sha384=%d status=%d\r\n",(int)sha384_ok,(int)status);
        hpkcs12_result_free(&result);
        status=HPKCS12_PARSE_STATUS_OK;
        bool wrong=decode_ok && (!hpkcs12_parse_ex(pfx.data(),pfx.size(),wrong_password,sizeof(wrong_password)-1,&result,&status));
        bool sha384_wrong=wrong && (status==HPKCS12_PARSE_STATUS_ERROR);
        printf("hcrypto pkcs12 hardening: MAC sha384 wrong-password=%d\r\n",(int)sha384_wrong);
        ok=sha384_ok && sha384_wrong && ok;
    }
    {
        static const uint8_t password[]="testpass";
        static const uint8_t wrong_password[]="wrongpass";
        std::vector<uint8_t> pfx;
        bool decode_ok=hp_test_decode(mac_sha512_p12_hex,mac_sha512_p12_hex_length,pfx);
        hpkcs12_result_t result;
        hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_ERROR;
        bool parsed=decode_ok && hpkcs12_parse_ex(pfx.data(),pfx.size(),password,sizeof(password)-1,&result,&status);
        bool sha512_ok=parsed && (status==HPKCS12_PARSE_STATUS_OK)
                       && (result.key_der!=NULL) && (result.certificate_count==1);
        printf("hcrypto pkcs12 hardening: MAC sha512=%d status=%d\r\n",(int)sha512_ok,(int)status);
        hpkcs12_result_free(&result);
        status=HPKCS12_PARSE_STATUS_OK;
        bool wrong=decode_ok && (!hpkcs12_parse_ex(pfx.data(),pfx.size(),wrong_password,sizeof(wrong_password)-1,&result,&status));
        bool sha512_wrong=wrong && (status==HPKCS12_PARSE_STATUS_ERROR);
        printf("hcrypto pkcs12 hardening: MAC sha512 wrong-password=%d\r\n",(int)sha512_wrong);
        ok=sha512_ok && sha512_wrong && ok;
    }
    {
        std::vector<uint8_t> pfx;
        hpkcs12_result_t result;
        hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_ERROR;
        bool decode_ok=hp_test_decode(empty_p12_hex,empty_p12_hex_length,pfx);
        bool valid=decode_ok && hpkcs12_parse_ex(pfx.data(),pfx.size(),NULL,0,&result,&status) && (status==HPKCS12_PARSE_STATUS_OK);
        hpkcs12_result_free(&result);
        std::vector<uint8_t> tampered=pfx;
        if(tampered.size()>=46)
        {
            tampered[tampered.size()-46]^=0x01;
        }
        status=HPKCS12_PARSE_STATUS_OK;
        bool tampered_reject=(tampered.size()==pfx.size())
                              && (!hpkcs12_parse_ex(tampered.data(),tampered.size(),NULL,0,&result,&status))
                              && (status==HPKCS12_PARSE_STATUS_ERROR);
        printf("hcrypto pkcs12 hardening: MAC valid=%d tampered-reject=%d\r\n",(int)valid,(int)tampered_reject);
        ok=valid && tampered_reject && ok;
    }
    {
        std::vector<uint8_t> encrypted;
        std::vector<uint8_t> plain_expected;
        static const uint8_t password[]="testpass";
        uint8_t *plain=NULL;
        size_t plain_length=0;
        bool decode_ok=hp_test_decode(pkcs8_keylength_mismatch,pkcs8_keylength_mismatch_length,encrypted)
                       && hp_test_decode(pkcs8_keylength_plain,pkcs8_keylength_plain_length,plain_expected);
        bool rejected=decode_ok && (!hpkcs8_decrypt(encrypted.data(),encrypted.size(),password,sizeof(password)-1,&plain,&plain_length));
        printf("hcrypto pkcs12 hardening: PBKDF2 keyLength mismatch reject=%d\r\n",(int)rejected);
        if(plain!=NULL)
        {
            hfree(plain);
        }
        ok=rejected && ok;
    }
    {
        static const uint8_t wrapped_length_32[]={0x30,0x84,0xFF,0xFF,0xFF,0xFA};
        static const uint8_t wrapped_length_64[]={0x30,0x88,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xF6};
        const uint8_t *vectors[]={wrapped_length_32,wrapped_length_64};
        const size_t vector_lengths[]={sizeof(wrapped_length_32),sizeof(wrapped_length_64)};
        bool rejected=true;
        for(size_t i=0; i<(sizeof(vectors)/sizeof(vectors[0])); i++)
        {
            std::vector<uint8_t> content=hp_test_tlv(0x02,{0x03});
            content.insert(content.end(),vectors[i],vectors[i]+vector_lengths[i]);
            std::vector<uint8_t> pfx=hp_test_tlv(0x30,content);
            hpkcs12_result_t result;
            hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_OK;
            bool parsed=hpkcs12_parse_ex(pfx.data(),pfx.size(),NULL,0,&result,&status);
            rejected=rejected && (!parsed) && (status==HPKCS12_PARSE_STATUS_ERROR);
            hpkcs12_result_free(&result);
        }
        printf("hcrypto pkcs12 hardening: wrapped length reject=%d\r\n",(int)rejected);
        ok=rejected && ok;
    }

    {
        std::vector<uint8_t> pfx;
        bool decode_ok=hp_test_decode(empty_p12_hex,empty_p12_hex_length,pfx);
        static const uint8_t sha256_oid[]={0x06,0x09,0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x01};
        static const uint8_t iteration_der[]={0x02,0x02,0x08,0x00};
        size_t oid_offset=SIZE_MAX;
        for(size_t i=0; (i+sizeof(sha256_oid)+2)<=pfx.size(); i++)
        {
            if(memcmp(&pfx[i],sha256_oid,sizeof(sha256_oid))==0)
            {
                oid_offset=i;
            }
        }
        size_t iteration_offset=SIZE_MAX;
        for(size_t i=0; (i+sizeof(iteration_der))<=pfx.size(); i++)
        {
            if(memcmp(&pfx[i],iteration_der,sizeof(iteration_der))==0)
            {
                iteration_offset=i;
            }
        }
        bool layout_ok=decode_ok && (oid_offset!=SIZE_MAX) && (iteration_offset!=SIZE_MAX)
                       && ((oid_offset+sizeof(sha256_oid)+2)<=pfx.size())
                       && (pfx[oid_offset+sizeof(sha256_oid)]==0x05)
                       && (pfx[oid_offset+sizeof(sha256_oid)+1]==0x00)
                       && (iteration_offset>=63)
                       && (pfx[2]==0x06) && (pfx[3]==0xAF)
                       && (pfx[iteration_offset-63]==0x30) && (pfx[iteration_offset-62]==0x41);
        hpkcs12_result_t result;
        hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_ERROR;
        bool digest_params_reject=false;
        bool nonminimal_integer_reject=false;
        if(layout_ok)
        {
            std::vector<uint8_t> bad_params=pfx;
            bad_params[oid_offset+sizeof(sha256_oid)]=0x04;
            status=HPKCS12_PARSE_STATUS_OK;
            bool parsed=hpkcs12_parse_ex(bad_params.data(),bad_params.size(),NULL,0,&result,&status);
            digest_params_reject=(!parsed) && (status==HPKCS12_PARSE_STATUS_ERROR);
            hpkcs12_result_free(&result);

            std::vector<uint8_t> bad_integer=pfx;
            bad_integer[2]=0x06;
            bad_integer[3]=0xB0;
            bad_integer[iteration_offset-62]=0x42;
            bad_integer[iteration_offset+1]=0x03;
            bad_integer.insert(bad_integer.begin()+(iteration_offset+2),0x00);
            status=HPKCS12_PARSE_STATUS_OK;
            parsed=hpkcs12_parse_ex(bad_integer.data(),bad_integer.size(),NULL,0,&result,&status);
            nonminimal_integer_reject=(!parsed) && (status==HPKCS12_PARSE_STATUS_ERROR);
            hpkcs12_result_free(&result);
        }
        printf("hcrypto pkcs12 hardening: digestinfo params reject=%d nonminimal integer reject=%d\r\n",
               (int)digest_params_reject,(int)nonminimal_integer_reject);
        ok=layout_ok && digest_params_reject && nonminimal_integer_reject && ok;
    }

    {
        std::vector<uint8_t> pfx=hp_test_pfx(1,false);
        std::vector<uint8_t> top_trailing=pfx;
        top_trailing.push_back(0x00);
        hpkcs12_result_t result;
        hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_OK;
        bool top_reject=!hpkcs12_parse_ex(top_trailing.data(),top_trailing.size(),NULL,0,&result,&status)
                        && (status==HPKCS12_PARSE_STATUS_ERROR);
        hpkcs12_result_free(&result);
        bool nested_reject=true;
        for(int mode=1; mode<=3; mode++)
        {
            std::vector<uint8_t> bad=hp_test_pfx(1,false,false,false,0,mode);
            status=HPKCS12_PARSE_STATUS_OK;
            bool rejected=!hpkcs12_parse_ex(bad.data(),bad.size(),NULL,0,&result,&status)
                          && (status==HPKCS12_PARSE_STATUS_ERROR);
            nested_reject=nested_reject && rejected;
            hpkcs12_result_free(&result);
        }
        printf("hcrypto pkcs12 hardening: trailing top=%d nested=%d\r\n",(int)top_reject,(int)nested_reject);
        ok=top_reject && nested_reject && ok;
    }
    ok=hp_test_version_check() && ok;
    ok=hp_test_key_bag_overwrite_cleanup() && ok;

    return ok?0:1;
}

typedef struct
{
    void *ptr;
    size_t size;
} hp_test_alloc_entry_t;

static const hdefaults_api_table_t *hp_test_saved_api=NULL;
static hp_test_alloc_entry_t hp_test_alloc_entries[4096];
static size_t hp_test_alloc_count=0;
static bool hp_test_key_pattern_freed=false;
static const uint8_t hp_test_old_key_pattern[]={0x30,0x03,0x02,0x01,0x11};

static void *hp_test_tracked_alloc(size_t nBytes,void *usr)
{
    void *ptr=hp_test_saved_api->mem_alloc(nBytes,usr);
    if((ptr!=NULL) && (hp_test_alloc_count<(sizeof(hp_test_alloc_entries)/sizeof(hp_test_alloc_entries[0]))))
    {
        hp_test_alloc_entries[hp_test_alloc_count].ptr=ptr;
        hp_test_alloc_entries[hp_test_alloc_count].size=nBytes;
        hp_test_alloc_count++;
    }
    return ptr;
}

static void hp_test_tracked_free(void *ptr,void *usr)
{
    if(ptr!=NULL)
    {
        for(size_t i=0; i<hp_test_alloc_count; i++)
        {
            if(hp_test_alloc_entries[i].ptr==ptr)
            {
                size_t size=hp_test_alloc_entries[i].size;
                if((size==sizeof(hp_test_old_key_pattern)) && (memcmp(ptr,hp_test_old_key_pattern,sizeof(hp_test_old_key_pattern))==0))
                {
                    hp_test_key_pattern_freed=true;
                }
                for(size_t j=i+1; j<hp_test_alloc_count; j++)
                {
                    hp_test_alloc_entries[j-1]=hp_test_alloc_entries[j];
                }
                hp_test_alloc_count--;
                break;
            }
        }
    }
    hp_test_saved_api->mem_free(ptr,usr);
}

static bool hp_test_version_check(void)
{
    bool ok=true;
    hpkcs12_result_t result;
    hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_ERROR;
    std::vector<uint8_t> good=hp_test_pfx(1,false,false,false,0,0,nullptr,3);
    memset(&result,0,sizeof(result));
    bool parsed=hpkcs12_parse_ex(good.data(),good.size(),NULL,0,&result,&status);
    ok=ok && parsed && (status==HPKCS12_PARSE_STATUS_OK);
    hpkcs12_result_free(&result);
    static const uint32_t bad_versions[]={0,1,2,4,255};
    for(size_t i=0; i<sizeof(bad_versions)/sizeof(bad_versions[0]); i++)
    {
        std::vector<uint8_t> bad=hp_test_pfx(1,false,false,false,0,0,nullptr,bad_versions[i]);
        status=HPKCS12_PARSE_STATUS_OK;
        memset(&result,0,sizeof(result));
        bool rejected=!hpkcs12_parse_ex(bad.data(),bad.size(),NULL,0,&result,&status)
                      && (status==HPKCS12_PARSE_STATUS_UNSUPPORTED_VERSION)
                      && (result.key_der==NULL) && (result.certificate_count==0);
        hpkcs12_result_free(&result);
        memset(&result,0,sizeof(result));
        status=HPKCS12_PARSE_STATUS_OK;
        bool legacy_rejected=!hpkcs12_parse(bad.data(),bad.size(),NULL,0,&result)
                             && (result.key_der==NULL) && (result.certificate_count==0);
        hpkcs12_result_free(&result);
        ok=ok && rejected && legacy_rejected;
    }
    printf("hcrypto pkcs12 hardening: version check=%d\r\n",(int)ok);
    return ok;
}

static bool hp_test_key_bag_overwrite_cleanup(void)
{
    std::vector<std::vector<uint8_t> > keys;
    keys.push_back(std::vector<uint8_t>(hp_test_old_key_pattern,hp_test_old_key_pattern+sizeof(hp_test_old_key_pattern)));
    static const uint8_t second_key[]={0x30,0x03,0x02,0x01,0x22};
    keys.push_back(std::vector<uint8_t>(second_key,second_key+sizeof(second_key)));
    std::vector<uint8_t> pfx=hp_test_pfx(0,false,false,false,0,0,&keys,3);
    hdefaults_api_table_t table;
    hp_test_saved_api=hdefaults_get_api_table();
    table=*hp_test_saved_api;
    table.mem_alloc=hp_test_tracked_alloc;
    table.mem_free=hp_test_tracked_free;
    hp_test_alloc_count=0;
    hp_test_key_pattern_freed=false;
    hdefaults_set_api_table(&table);
    hpkcs12_result_t result;
    memset(&result,0,sizeof(result));
    hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_ERROR;
    bool parsed=hpkcs12_parse_ex(pfx.data(),pfx.size(),NULL,0,&result,&status);
    bool content=(result.key_der!=NULL) && (result.key_length==sizeof(second_key))
                 && (memcmp(result.key_der,second_key,sizeof(second_key))==0)
                 && (result.certificate_count==0);
    hpkcs12_result_free(&result);
    hdefaults_set_api_table(hp_test_saved_api);
    bool ok=parsed && (status==HPKCS12_PARSE_STATUS_OK) && content
            && (!hp_test_key_pattern_freed) && (hp_test_alloc_count==0);
    hp_test_saved_api=NULL;
    printf("hcrypto pkcs12 hardening: keybag overwrite cleanup=%d\r\n",(int)ok);
    return ok;
}

int main(int argc,const char *argv[])
{
    return hpkcs12_hardening_test(argc,argv);
}
