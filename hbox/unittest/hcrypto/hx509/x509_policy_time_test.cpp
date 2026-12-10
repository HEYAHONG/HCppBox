/*
 * hbox 单元测试
 * X.509 CRL有效期与名称约束测试。
 * 证书/CRL样本为内置DER(测试内部签发,固定有效期)。
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "hbox.h"

static const char x509_time_ca[]=
    "308202fc308201e4a003020102021470ca0f416fdc6e085f106f404fd3176b415385ea300d06092a864886f70d01010b"
    "050030163114301206035504030c0b43524c2054696d65204341301e170d3230303130313030303030305a170d343030"
    "3130313030303030305a30163114301206035504030c0b43524c2054696d6520434130820122300d06092a864886f70d"
    "01010105000382010f003082010a0282010100d39018cf28fc7ea0d2b7b900205907e212828531c4e1ac60e5eba08524"
    "11a8acc0994bb7266d026eca72dfa6d5daf6245b8d3b5afbbd7af279269b523a0633b89e7ad11f393ca6d197a30fd7cf"
    "c4acc3f423bb92bea982575898fa57f6e301fbdbea90c8a6f5b071618875a1606816b9b7eb42906ffed39dcd3ea6427d"
    "5ec7da9086942c953869e2072e39cc77880482373c45317fb884021c9fcf088baee056ab5762c19c437a518dbb0c4fd1"
    "7e7eea2d931d32cd221aec0a49649bbb6a36e5363765a80b9cfa445f2eb0fac6129ee254efe38ae304f61fe98ca3940b"
    "d0bf0877b22caf54ea2bb42d9aed768900b544e7bfd17d841d81760b7ef023655ea0df0203010001a3423040300f0603"
    "551d130101ff040530030101ff300e0603551d0f0101ff040403020186301d0603551d0e04160414ae1b0d840553c51f"
    "cfb74e073ee163749a4d16c7300d06092a864886f70d01010b0500038201010029f8400b71312ae66e9a13c552cca54e"
    "02567986d2f4810c681803bf19d2637cc4d5241626b8bcda2a354456d53362cb94c4b88f2a9eac57935e02d4e02614fb"
    "dbdebb978b33a65d30a9b1922bf39f03ab31cba1148737b7d56d1ff62c38a8df43734c5bac018f0bef248566833fe69a"
    "e1c7552bb82aa1384de776ed7b923b5f43fd63719994bef2d1f809a1de28e266d548afd3a0a10332072478772a1e64f2"
    "97cbfb90a797770eca2865f52e19e7020e2dbebb47d3f94188b74dc6078595cb156a1fd107fb9550fc589eabb5fe7555"
    "4f96d3ec573ddcd25670b9caa6be48ab00b06768459131ea6ab60f1e4b5a913815048aab40a5bfc108d6623d2db7a9c8"
;
static const size_t x509_time_ca_length=768;

static const char x509_time_leaf[]=
    "308202fa308201e2a00302010202144fef732371cb6254bd6a364e46eb85b51252fa15300d06092a864886f70d01010b"
    "050030163114301206035504030c0b43524c2054696d65204341301e170d3230303130313030303030305a170d343030"
    "3130313030303030305a301a3118301606035504030c0f63726c2e6578616d706c652e636f6d30820122300d06092a86"
    "4886f70d01010105000382010f003082010a02820101008d89e7f8c8fa1bbd1a960126404cf06a220e68a2403e6fa24b"
    "3a251aa299fadb2f3378f0c15febf0aef1d82f0c301302e79617672ea20ed3ae891848dca9f15b0da730e2774bd0f513"
    "ce9e1cb766e904bdbbaa5e1321fc3829a6ebe6d180fcc362b61e236ff0ed90b12782c1951e2768ebdeea86ac3bb4d439"
    "715590b575c478ef9187cdee3e12bafe72731b7643044523ffb8de0592bf59df1807a44d386b65275293a520b1726a28"
    "bef73035283a32984c1234dc0ee4ae612f5078fec5df6255594b4a2cc1080ce18985c8400a3f4d9f79b6251d86cbcf11"
    "7543d187eba0e698ed7480bd734c56b5300fa4d5050e570829c10a4f23180720b19be2a294d2050203010001a33c303a"
    "300c0603551d130101ff04023000300e0603551d0f0101ff0404030205a0301a0603551d1104133011820f63726c2e65"
    "78616d706c652e636f6d300d06092a864886f70d01010b0500038201010034d024d1a43d3d80845e0123fad2945f80cb"
    "a3793a30325c119b985d4efc69f0e78e4930b05362564b27767c10c5594cf5e5b958360ad9de05b3f01db47d287da5d6"
    "15765bd2deffa2730bc19c38b09e8676694fe987e599215cf9e799bec8260b379ec2499e08e4d5e2800d1cadfbfb237a"
    "5c946823888e44574dc914fa974710b6324ce418b2e253f8d5abeadcc8eb8e6f83616a194f4ce7da5ea2a912e2a24218"
    "d63e48f0ed094cbe840feb78c20fb99beee14dc7b957b510905005f2da2e3f4508071b0d81e4ff483820ff693c98142c"
    "93778e5d127586c35c54bb8936b3609fa3a641cdd3dc8bcde810133e9dc15a024e263e4835171b70b457d0612b86"
;
static const size_t x509_time_leaf_length=766;

static const char x509_time_crl_ok[]=
    "3082015e3048020101300d06092a864886f70d01010b050030163114301206035504030c0b43524c2054696d65204341"
    "170d3230303130313030303030305a170d3335303130313030303030305a300d06092a864886f70d01010b0500038201"
    "01008a843172b66529a7ab81311f94f439e225bc6d0836a660d6a915706607f7f7110625a3f5096a12eceb7a2da25e93"
    "de5392bf574312f4f6f568f578064aaf0fbdbb4d1c9428194ea7df68d1945c0116eeba9d7274f9ba707b8c31c7987423"
    "d4b32d0124e978ad209fb48eb960c69d29321b6e16e3021b10b7988816b16577ad2b4f03ea43a0d72bb8a41410e4f5f3"
    "985a578f79296269a0ae9e9b224ffa72517672bcb7b2a9029fad1eae1ed1307ba02b2262c0ba3af3e7011781d29490b2"
    "11972a26cffbc5d4947a17702e9ded0f0527c3bcf53b7ecadde3eabe9dd9941c8e460e3cc2fe652bdbe48a2899d7dc88"
    "01ea75b9e4e40f84de133a773c984a4434ae"
;
static const size_t x509_time_crl_ok_length=354;

static const char x509_time_crl_expired[]=
    "3082015e3048020101300d06092a864886f70d01010b050030163114301206035504030c0b43524c2054696d65204341"
    "170d3230303130313030303030305a170d3232303130313030303030305a300d06092a864886f70d01010b0500038201"
    "0100030c478b9a918bb089460082bd834fb7541699d325d1348e0869c04d8421b077f364c7f6924b603e37a5ba83eea4"
    "45d37b8252b71e7579e32da7ddaeb57e3b9f521e48545c195a13217627b3e6dae3345f9629ceeaa28f33fa0941796539"
    "663698bf678fd27ecf93056e98d9adb3648286e0c3eba271fadd4692e705750c6b136e6592b38f9a557713df9a89e04e"
    "cf5b90054262c6996644da1b57fc64e56b8f2cac5ed05265f372b12b680246f77b1c4644ae2ef5c9088a881845128fbc"
    "1feb4c24868c87350375d7b91d96fffa5f7a553d460f1b7f27ed480cbc0d36a8cf1cf5cf427df4778b5d74f5c8702878"
    "bd9f185d2b3742a1641f3cc070f729ff8c14"
;
static const size_t x509_time_crl_expired_length=354;

static const char x509_time_crl_future[]=
    "3082015e3048020101300d06092a864886f70d01010b050030163114301206035504030c0b43524c2054696d65204341"
    "170d3330303130313030303030305a170d3335303130313030303030305a300d06092a864886f70d01010b0500038201"
    "01001addec4ac9dbc4586c37eaa357119596ca89e9a4d5a186a6a3bf7466af7ffc5d581f0c352722046ffbc38a1fc20f"
    "71b13cb711954aa5294a41aa99ed4f70f3f441b6f57e0de3955edc4bb85a1ef446a157dd14914190f6f4531e139bc773"
    "3aa417a6edd8a56b850b8610674a8afe0eda6bd28d826c2bfcea8b74e8d9c4e4379838f3027dec884a1d263585d634da"
    "d965c11ea4c5e9c991c1335c387d60413dca6a31782db7e69d7e87022bafdd08c78c567a90177ad59470038abcdb995b"
    "24c14948557847c6736bea96cff09a3e6a8f5a9d79efee3f5214296c5dd9eee5f891aafdbaec66a8683cb7f3714df395"
    "2a32783f920d822c37dbdddc5a5868a890c0"
;
static const size_t x509_time_crl_future_length=354;

static const char x509_dns_ca[]=
    "3082032830820210a00302010202141762db1a18851dd328a2384b855261c6701926d0300d06092a864886f70d01010b"
    "0500301c311a301806035504030c11444e5320436f6e73747261696e74204341301e170d323030313031303030303030"
    "5a170d3430303130313030303030305a301c311a301806035504030c11444e5320436f6e73747261696e742043413082"
    "0122300d06092a864886f70d01010105000382010f003082010a0282010100a6726271cac432289ffc8bb378e6acc187"
    "1d53a8c42fac72623396e84fedcd5739d3e2e4ad3766ffbc7469b96509d74ed5d65d551817dc6855ba81b6d7ffdc302b"
    "638218f58ee8e96ffe88e32bf58861058262915af86ae5d819926078fdff9878f64ac95eb7c51e447223236a7148b8c9"
    "8b3b8367153bcd01813d8c332af9cd90f3a65cf8871ba8dcec9e3fa4cedb108e7306e277c9d92d127d6993daaf4d0b62"
    "99b9b441becd4904c873e88cf2ae58c945b236c2cef6e7fb5bc1baf55cbcf2ea27a7a3e86d44cb34f26809235a5d2809"
    "d02b2fb763e27cd889fd71d510f0a685c5b3fd17302c414b505a92c52859e39df83ac86d7e227256a7d40fa20bfa2302"
    "03010001a3623060300f0603551d130101ff040530030101ff300e0603551d0f0101ff040403020186301d0603551d0e"
    "0416041426c18ef3b1359a97104d37a6a4038eac0b550880301e0603551d1e0101ff04143012a010300e820c2e657861"
    "6d706c652e636f6d300d06092a864886f70d01010b05000382010100642928b7e636edf3bcdd3d93bb363378e9bce5ed"
    "0b099d2b22340028993447b70ada2cd034aeac9abd90b920d5df4e163caa7b86fef9dd0c80599648d1d235e0cf226e27"
    "b59946ec4f882c4d694c8770a317b45d1a5f4e626a22a9ac0fad848eb46e0f5972d9540cbd2e4b11f72c6c6cf3646776"
    "e8800662fc48a99917235ec6b9d3a1b5897bbcdc093950e0757164f04d1e5cc7d88498e6f484a5e8cda1344e47077c5f"
    "47e443b52bebe89cce7394bcee2f50f1fb7f64025006516140b385be8740e63ddbc8899e268607380a67cebfb216e6bd"
    "ddc3fbe828f52e5c1f199ab0781f638a56693c5af453a42b7cd3419bd363f99d6935fcfb7e9ed5ced541fd89"
;
static const size_t x509_dns_ca_length=812;

static const char x509_dns_leaf_ok[]=
    "308202e4308201cca00302010202144f297e46af95cb5884e7893d09815131df131fc5300d06092a864886f70d01010b"
    "0500301c311a301806035504030c11444e5320436f6e73747261696e74204341301e170d323030313031303030303030"
    "5a170d3430303130313030303030305a301a3118301606035504030c0f7777772e6578616d706c652e636f6d30820122"
    "300d06092a864886f70d01010105000382010f003082010a0282010100db31e353ee2b3ebb5d1599cb746ae76d6a5e53"
    "78c7f5dfb29ea925212d09d5f82784367f1ef938d427ba4441ffb199d93197d13379570f284bababfc2dc6979b0d28b9"
    "38d96cdcfc2a399d79180aa9f4def399c1e48c3e8ea1c6827962684b1165fedf0364b56155a0ef0957751a6a046b71f3"
    "99d1b7ef90947d1df0b253200940b52b186080cf09d36fe8c3096598d17774f00f40d12603654fa95d480f0733929db5"
    "9efd0c462fa29aaf3e3f4731415cfca76cab12b9fd57380ca06e58c6fa6f93a4a0290258cb86f4da59d87958826b8165"
    "4017c81840292e43100c6002f02865c15e1b6ac949dc1d27daf9ba7cccc17f9be747d80df53529f32fd035920d020301"
    "0001a320301e300c0603551d130101ff04023000300e0603551d0f0101ff0404030205a0300d06092a864886f70d0101"
    "0b0500038201010044fcbd62dd6e1c7a77200b6e5efd1bf625e1f4f230a95c115314c66f4cdd1c5d05381d1b28d5983d"
    "6508e1a41fbba54a1f274b090d70b88f2787ebdad2333da8ea849683948bbb9519983bee5131f75f6b64cfc75cad2c5c"
    "3184434ee4ee92a1a5e9f747e1c3fdb2af66e1135226c1b1291a39a0bb82fe0c175d9aa5f8abac5e3d3e64748b2ae94b"
    "0cf25cef26ce1906954aa588fe2d5d2f222b18ae0de33b4ccb8f9f29866a4c3b208aae068b957beb576727d04a88e8f3"
    "e433d086830906afa7acba990dd413f30ec1514727cd02940ad5846290b6d73134a5026571b690fd885e83513b5a135c"
    "4456e7fcb045319b03c87ec968303481d763799cfa8ce2ee"
;
static const size_t x509_dns_leaf_ok_length=744;

static const char x509_dns_leaf_bad[]=
    "308202e1308201c9a003020102021417f13d122a93d1db5b9867e0d65c84026b801264300d06092a864886f70d01010b"
    "0500301c311a301806035504030c11444e5320436f6e73747261696e74204341301e170d323030313031303030303030"
    "5a170d3430303130313030303030305a30173115301306035504030c0c7777772e6576696c2e636f6d30820122300d06"
    "092a864886f70d01010105000382010f003082010a0282010100cd643b197220b546e2651d6acffb3498defd9f666dfd"
    "ba029c4f40a837dccdd0d17482f97d3394dc1f7c371a04059ef39133ffed800d7572f23b4067c9228b578992a2a9544e"
    "f8a4af6f8adbedf9008b4cc28b37f9be5b9107648935f0819c5419e0429e505e031a9ccb9ea70df59da8732468a11be7"
    "fee93409028738ccdb83bd14eb2354a710883f5fc12f51e9a6fcb93a5a6e50c808c67c4b6f5489018a4267c6cd402c35"
    "0209bf5e48836741d530dfac9386d7616b2064dd4c2ec199c9948bbbb529de0e1f47414b70bb5d4d616914860324a73f"
    "3e70fb1a3dbd43b5138d720fc14892c8f1c8b4507a1a7186145cf13ed1ef4bb18de8306bcd5596ce08990203010001a3"
    "20301e300c0603551d130101ff04023000300e0603551d0f0101ff0404030205a0300d06092a864886f70d01010b0500"
    "03820101004ddb978d38753bc987e0b082a05b7e736da105c257eb56cc8c87003e672ac3a55e64ea7ae4a9f19ab6188c"
    "3924414d62f397cee88bdc4b3878c9cdcb42ea928b992f3f00ebae3055beabdd22d2dd71e0a5ffb761b43a9cf8648dcd"
    "f5d09aea09d413ed8d56db76e7add1382063270eb19acd0f510104e8724ee6ffe2fe96de4f398c02cce62254f1bad3d6"
    "ab240acdc3bc3cc062ae4974a4d1ddc5ae2ef10a14bb56d21153ec75d51737c535d7ebbea809e2b944b06f0ee0f9afde"
    "32101cbc43e84d3fb94e3e1dd8d8daa907f600ac1db2ef048b75246093304ca8873a7c3ff2dd65cceec76a35fbd01ba1"
    "e818c1b9e9efe283ba72dc3ff3ba229a4f0d0540e9"
;
static const size_t x509_dns_leaf_bad_length=741;

static const char x509_dns_leaf_san_ok[]=
    "308202f3308201dba00302010202147eae5cb4360346595af709cac8a2f69194b037b5300d06092a864886f70d01010b"
    "0500301c311a301806035504030c11444e5320436f6e73747261696e74204341301e170d323030313031303030303030"
    "5a170d3430303130313030303030305a300f310d300b06035504030c04676f6f6430820122300d06092a864886f70d01"
    "010105000382010f003082010a0282010100cdaceb62d0846ea6673b592d8e1ee70e4cbc1c2c775cb9222a5ce5843891"
    "1749e84cca57e4d41345727a8535dd91e6451c2ad9920b50d568ecf997291158083c7e9dc44463e6652515401a54d612"
    "4e747d19ebc92eef79e8067e9678005a7b30f575e46eb918a1a197d76c3fea6d298f3650549ed4c8ac2f322e00eb9458"
    "bcddd76b6b2d6b5260bb137d3628d996f416233b4bcd673dd178a7d0ebf1f1488a6a62bbc0ba1575d84d441f127bc45c"
    "0d56075a1c8d5b4f8080227f7c90b8641c959a912d4248a411d8100acfc96cc74f3c51cf7be1586d9108c93f7cbbc606"
    "c759caeb754148e67d150c49cf8158251e47ed652f396f0caa333379def563db46cd0203010001a33a3038300c060355"
    "1d130101ff04023000300e0603551d0f0101ff0404030205a030180603551d110411300f820d612e6578616d706c652e"
    "636f6d300d06092a864886f70d01010b0500038201010005113850e65a0bd3c9a78c8056f2f8fdaf0d9b85848c30a02f"
    "13e9365f43afb6d20f47a5752c61ca88c12d61aabe8287986317e5d207eaf51799f105e5398831c47a8068a515aebc54"
    "3bbaf900aa1e23e2e59ee74a5fe3b8112fc412b1c675a467e4960bcf82b00f8603cf47b519a5e6c73c195a19fcf8bc7d"
    "a8e54516e76004ae39b06025cf344c080cc3507e67ca6c83498a311a1c6adcb019d60cb4fbae1fd0f6ae38d26e722f90"
    "bd37dc376b771f600fbce5230269b6efd56909fd8d07263c3f89bf2b02a70f3cd241fe887579930fdc498a39a0c28837"
    "79888a8144fee5c3af70ec11248cfbb1ca859723bfc257ec972bb28d83be202a2bdf9508ea4fdd"
;
static const size_t x509_dns_leaf_san_ok_length=759;

static const char x509_ip_ca[]=
    "308203223082020aa00302010202147a201c800b65c496930e937d2c8ea813984479d1300d06092a864886f70d01010b"
    "0500301b3119301706035504030c10495020436f6e73747261696e74204341301e170d3230303130313030303030305a"
    "170d3430303130313030303030305a301b3119301706035504030c10495020436f6e73747261696e7420434130820122"
    "300d06092a864886f70d01010105000382010f003082010a02820101009a3aa26ebbf0f2949e4d030f47382de5ede282"
    "f44368140f2671b1976bbb4ec6fad1828f61218ded5c51efa526ea97304d6f812f4bf5e4af25832431b893c7d10fda8c"
    "66431058b7c1e28e08e318754c40f3112ba6bc81fc72798689770261eecbdc9205f50b1ccbe23a0e97f4f13bdc8403fa"
    "8bbd40006cca3fbc9b8d384d621e8f73c3f92027bb003530ab36c0819157e8cbd98464aa445306859deb1dde341893dc"
    "00a2d06068acee303a9af528bb7dc7a30f81f0843ee15b24fe2213bff1c8d4348ec8f93b463ecbe4ba6d70344c30d152"
    "0f19ce5a0e3a4e6bcda342e2aadfd5dd00ffe04e22ad3e8702cda5f8639fb7be11dae585b3b8179a5e10c4c293020301"
    "0001a35e305c300f0603551d130101ff040530030101ff300e0603551d0f0101ff040403020186301d0603551d0e0416"
    "04146ea5965a3516f2fbf66c8a2f607f20ec1576b460301a0603551d1e0101ff0410300ea00c300a8708c0a80000ffff"
    "0000300d06092a864886f70d01010b050003820101002b29bd1ae1ae56bce3cf72aa395d563e89964ca8e7ac44d42c4e"
    "8b6d16bf6fe2b8014e2260d88f06a697ff66e25d168540b044322d578041b1c01a85348366ac6fc06a9b1035a1e64e9a"
    "6218bf8bc0d8e57ab61cdb105ee042c4896fa35ea78a5357881d0c325d9130ea79434d86507387417e1b165ece16c074"
    "774621bbe7a7ee7feaaa1fc79113c10bd308297571d7eb15c4d36a3ff19e30e5b54b4254687fdf06b335635c95629466"
    "23fd4b85e3ff198963ace4562256de7f5d27465e7101c6c875fce03bddf6b13c624089234fcdf457e04093bf99537f36"
    "6e2d1508758c4a1865dd7d39d63ebd0980a09734a12f118e103f7a08c2b9206679c510b414c8"
;
static const size_t x509_ip_ca_length=806;

static const char x509_ip_leaf_ok[]=
    "308202ea308201d2a00302010202146d1872da02673a0a5854614ccbbd7ce94441beef300d06092a864886f70d01010b"
    "0500301b3119301706035504030c10495020436f6e73747261696e74204341301e170d3230303130313030303030305a"
    "170d3430303130313030303030305a3010310e300c06035504030c0569702d6f6b30820122300d06092a864886f70d01"
    "010105000382010f003082010a0282010100ec3048345a1e494343df7d52bbff8db5a5c4ed7dc9da2c0b710f3d350713"
    "75527d72f3b67aa4b1f7a141bd8b306467316777582cc446d20c6ad5299c4cea41f5a47b5896197bbfc5c0c5bdb41bac"
    "ae2d0d729129cfb788c78373646d1a20bdd224b04e3bfb823c73d98145ada949747cb0bfc00824309b8fb69d68d3c3b3"
    "b85a906421046326085d6ac1e1513b62f08b96fbce8ec1c0e27e35cec618130f12dbc56d7d04f691dcda871d4fd119dc"
    "ab1c7044059f2c965f582c971618b4bf78e3a509ccdc483752840ea45855245f570e14ccf71b0b8df0190bb164771776"
    "9413e28e54b8efd01f2633ac40302636bb347f5459b1dc2736a4d93d087fb9d616130203010001a331302f300c060355"
    "1d130101ff04023000300e0603551d0f0101ff0404030205a0300f0603551d11040830068704c0a80102300d06092a86"
    "4886f70d01010b050003820101002d7b0e91aace64bbc25aff3a7c9d1ab30276b9c31ddc0bc3b739b190431d787a353f"
    "c15c3f0026cffe2ea22daaa58fa025822d302da0516f5c8ff58e70298de063d916e3da3b15e2ba6dff8263b6f8a4b30f"
    "8b182ee1f561b4cf8c4bd1c2a66f8d018e9ad03a4838f0f5e4b17b1e86127d03f53c79d40f3eaca0f6ea9875510fb5c2"
    "f5dc1f0f3cc141d99e1e0f91b1da018cb2896793dbda588d74942f4870c8579ad8d9e301b0a8dc57519f9fdfa3af02de"
    "a6438d4bf48395da2c3c0ff52642bc128b98a3bda1ea2fef17264ed98d235badd2e91e67c3582437bc16f8505b78ae10"
    "d0c767ce00062c8c902bf52b6e5d462b118d29b1b3ff1da40edce857d977"
;
static const size_t x509_ip_leaf_ok_length=750;

static const char x509_ip_leaf_bad[]=
    "308202eb308201d3a0030201020214012b27aa7f0c88f8bd40403b694f63c84457a4e9300d06092a864886f70d01010b"
    "0500301b3119301706035504030c10495020436f6e73747261696e74204341301e170d3230303130313030303030305a"
    "170d3430303130313030303030305a3011310f300d06035504030c0669702d62616430820122300d06092a864886f70d"
    "01010105000382010f003082010a0282010100bad52c47294eda0cf5573a0e5db11cf83082b758df216590d977ef87c1"
    "95910215456c48990485e037841da4d2a1d3c0829d8a38eadd0c444f03f82d3a7f1f0fee1f5a60bbf4d072f5c0dd4407"
    "e172f4d899ceff656a15e2f061da806037d6f83f629764cf0adbfe0fa14bc372ee2831ffb2a3f09fe8816f19c4400b43"
    "8a1f2739e40399a4c061ab0ad703aaccfa6c33af238134d1a13fed3d5ffb027e8d06bb363dc0258ebe62dfc810796342"
    "b01a34ab88fead16ed05cceb2a7ef9bfaf964520e721ef6e0775478c6e257fca7f70bfa85a139d8376b6326987e37431"
    "c07c3f03cefdb77f5ede30e0b67d05b2dac4b5b858fdadac8d8171ead8dc133455a0ab0203010001a331302f300c0603"
    "551d130101ff04023000300e0603551d0f0101ff0404030205a0300f0603551d110408300687040a010203300d06092a"
    "864886f70d01010b050003820101008d1638ad63a0707ba999fb7c39ad2538725bc5b735dc168e71b5453234e72468d0"
    "6874c9be8d368ebf44f2b3b66d592a323045069c615dceaa128aedc59be9642e0c0d81beb0e3c9d06eee7e4ae1b7bccc"
    "6418258f693170679e021ac8319f9445e333525fdf90f560a2e66899c1b8d4f5bce5e99da388e205e974b7cb0ccae6ea"
    "c7c8ca408f716ded56f9f9678dfeafdde341b9c06bf9863a86ddafee1a9c5c814644cf81e045479b96e8777a6300e99e"
    "62eae49d771f20f9d345afca60172d99c1f45ff424e697ef4514ad5132baa5b45e8ba89effe720ae426d422c10354581"
    "08065c6ac274a52ff5b1159458bbc5d1a85ebc9db2c3c3f4c99b91403802d1"
;
static const size_t x509_ip_leaf_bad_length=751;



static const char bad_othername_namec[]=
    "308202cd308201b5a003020102020102300d06092a864886f70d01010b0500300f310d300b06035504030c04526f6f74"
    "301e170d3231303630323133343233355a170d3231303730323133343233355a300d310b300906035504030c02454530"
    "820122300d06092a864886f70d01010105000382010f003082010a0282010100ad04db04d6be3da319c3f82e7a737cbc"
    "46bf43c7611b48e7c12b7bf2a91a5edd5afc22a933f3561b514bf539ce6b48f79a3ad927dfde3f377c4df270f1aae935"
    "3a052fdad9e9eaacdd0078e4e21fd20008be437834dadeed422733d0a976231d35ffe395d2568bcc8f232a200ceae107"
    "99ad01525f0ac77d727e0998c9dca90719d0cb682639b5d32f8d9fa2e2d5e7d5f7343def833c298d78be13f2c46925aa"
    "245633ff8cdd4ce1864942771c982c6a69f6da2e2a3c1a3b79e7190d65aa06c921fb3472244775cae1fc290ae734b24a"
    "909e7a9d4dba68f0ce637bb3e8cfb63a0199b5968dcdca16711f4c17addc58175dab61d9fa712986521c3d38e3feb791"
    "0203010001a3363034300c0603551d130101ff0402300030240603551d11041d301ba00e06082b06010505070809a002"
    "050082096c6f63616c686f7374300d06092a864886f70d01010b050003820101006b5d98b5eb71a594fe96592c42279c"
    "69c7515725aea6c10d307784fa11dc0f0734f4cddce89be3174601d37715052451adaf0c095e2934d2b57c649f29bd10"
    "d19134e9b33abfeae3256fc275479bef2a2ad5593ad29a5ebdb0ec7fe1264aaefa906268a1c621f3ca8ba4bed0548350"
    "1b47dcb8c7c1b36a13a2725b206717592ae3e7221a64c46b011969f7bca747aa6102bb9f29b941624d4d40825950ef95"
    "208b443417c03dee1064c9ef8c53be86a98bcef540cf4e3cd2234c6b5fbe4663bae93c588bb6fe9ca18852da274c6a6d"
    "1eca56643b6707ecbea9de966c7d587afe41a192f1750026e021481120780eb0c1055dd064f95517466b2d616a32906b"
    "53"
;
static const size_t bad_othername_namec_length=721;

static const char bad_othername_namec_inter[]=
    "308202c9308201b1a003020102020102300d06092a864886f70d01010b05003011310f300d06035504030c06526f6f74"
    "2032301e170d3231303630323133303331315a170d3231303730323133303331315a300f310d300b06035504030c0452"
    "6f6f7430820122300d06092a864886f70d01010105000382010f003082010a0282010100bdf8678d697986717579c26f"
    "92adb501639f1e13ec413ff98ee140feffe0a0015ab4aaf8d3e93b272dea43bf4544b05fda5e3232e9fc2bb64f3057d5"
    "abbab74a588e98ba91ab451fd44ca1f0a7504d673940884db6d94368ff04303ba84c92b63485137a757fcb97abad6349"
    "9756bc97e91b23a3ee293cb38808b9db81e36bb047e27439ae4daf6f79dce2f95101866d91ed8c31e1d2c5986f9198ff"
    "52d01f02ed9097d6ae73ab1f5621ae681738b12852d85eeb9909c99a67f4faa5bacbd568615ebc1c2ec4b0edb65035dd"
    "698858d93a3d6a5d38add2f4ac30f0d35f19f156dc5ba9703ce9207dba500e5f5fbee1457f16ffdadeeca11b0072e2ab"
    "fa06d6990203010001a32e302c300f0603551d130101ff040530030101ff30190603551d1e04123010a00c300a81082e"
    "666f6f2e636f6da100300d06092a864886f70d01010b0500038201010080f5a5a1a4775433ff72c741d18245b933c212"
    "cdcf371736e1bf7ff7dacf07da0a65c6af97a9f2087683a8b209da122d35ca73e7706e885aa8f885f3aea32a28ad9037"
    "726b9b023907ad3bbc55a32064be374b0bf259d6bb6ada423a8eeb19dcfe2cbf611ff8dcc212ed12aa01f93763eb03a9"
    "d4ed789dd08b8b45d7a017b3b02a661ad8c5eda22e9ecbbacb124dedbfe74dc2a1fd7480c63a6c6ba1a53574db7c9c8b"
    "04052292c435293896f0bc85f48463724a647f5447f69a810fcbd57ae9c4a573943c639fb1e2f90005dbbd823a88def4"
    "682c4a922470a97ed92b494bf4e87e861695aaa74f9c6c5bf8edd95fff3c16f2af5a289c9dfb4cc79ea5cefe07"
;
static const size_t bad_othername_namec_inter_length=717;

static const uint8_t nc_ip_permit[]={
    0x30, 0x0E, 0xA0, 0x0C, 0x30, 0x0A, 0x87, 0x08, 0xC0, 0xA8, 0x00, 0x00,
    0xFF, 0xFF, 0x00, 0x00,
};
static const uint8_t nc_ip_exclude[]={
    0x30, 0x0E, 0xA1, 0x0C, 0x30, 0x0A, 0x87, 0x08, 0x0A, 0x00, 0x00, 0x00,
    0xFF, 0x00, 0x00, 0x00,
};
static const uint8_t san_ip_ok[]={
    0x30, 0x06, 0x87, 0x04, 0xC0, 0xA8, 0x01, 0x02,
};
static const uint8_t san_ip_bad[]={
    0x30, 0x06, 0x87, 0x04, 0x0A, 0x01, 0x02, 0x03,
};
static const uint8_t nc_dns[]={
    0x30, 0x12, 0xA0, 0x10, 0x30, 0x0E, 0x82, 0x0C, 0x2E, 0x65, 0x78, 0x61,
    0x6D, 0x70, 0x6C, 0x65, 0x2E, 0x63, 0x6F, 0x6D,
};
static const uint8_t subject_cn_ok[]={
    0x30, 0x1A, 0x31, 0x18, 0x30, 0x16, 0x06, 0x03, 0x55, 0x04, 0x03, 0x0C,
    0x0F, 0x77, 0x77, 0x77, 0x2E, 0x65, 0x78, 0x61, 0x6D, 0x70, 0x6C, 0x65,
    0x2E, 0x63, 0x6F, 0x6D,
};
static const uint8_t subject_cn_bad[]={
    0x30, 0x17, 0x31, 0x15, 0x30, 0x13, 0x06, 0x03, 0x55, 0x04, 0x03, 0x0C,
    0x0C, 0x77, 0x77, 0x77, 0x2E, 0x65, 0x76, 0x69, 0x6C, 0x2E, 0x63, 0x6F,
    0x6D,
};
static const uint8_t nc_dir[]={
    0x30, 0x18, 0xA0, 0x16, 0x30, 0x14, 0xA4, 0x12, 0x31, 0x10, 0x30, 0x0E,
    0x06, 0x03, 0x55, 0x04, 0x03, 0x0C, 0x07, 0x41, 0x6C, 0x6C, 0x6F, 0x77,
    0x65, 0x64,
};
static const uint8_t subject_dir_ok[]={
    0x30, 0x12, 0x31, 0x10, 0x30, 0x0E, 0x06, 0x03, 0x55, 0x04, 0x03, 0x0C,
    0x07, 0x41, 0x6C, 0x6C, 0x6F, 0x77, 0x65, 0x64,
};
static const uint8_t subject_dir_bad[]={
    0x30, 0x10, 0x31, 0x0E, 0x30, 0x0C, 0x06, 0x03, 0x55, 0x04, 0x03, 0x0C,
    0x05, 0x4F, 0x74, 0x68, 0x65, 0x72,
};

typedef struct
{
    const char *hex;
    size_t length;
} x509_test_blob_t;

static bool x509_test_decode(const x509_test_blob_t *blob,std::vector<uint8_t> &out)
{
    if((blob==NULL) || (strlen(blob->hex)!=(blob->length*2)))
    {
        return false;
    }
    out.resize(blob->length);
    for(size_t i=0; i<blob->length; i++)
    {
        unsigned int byte=0;
        if(sscanf(&blob->hex[i*2],"%02x",&byte)!=1)
        {
            return false;
        }
        out[i]=(uint8_t)byte;
    }
    return true;
}

static hx509_path_validation_result_t x509_test_validate_path(const x509_test_blob_t *leaf_blob,const x509_test_blob_t *anchor_blob,int64_t validation_time,const x509_test_blob_t *crl_blob)
{
    std::vector<uint8_t> leaf;
    std::vector<uint8_t> anchor;
    std::vector<uint8_t> crl;
    if(!x509_test_decode(leaf_blob,leaf) || !x509_test_decode(anchor_blob,anchor))
    {
        return HX509_PATH_VALIDATION_ERROR_INVALID;
    }
    hx509_certificate_der_t anchor_der={anchor.data(),anchor.size()};
    hx509_certificate_der_t crl_der={NULL,0};
    hx509_path_validation_params_t params;
    memset(&params,0,sizeof(params));
    params.trust_anchors=&anchor_der;
    params.trust_anchor_count=1;
    params.validation_time=validation_time;
    if(crl_blob!=NULL)
    {
        if(!x509_test_decode(crl_blob,crl))
        {
            return HX509_PATH_VALIDATION_ERROR_INVALID;
        }
        crl_der.der=crl.data();
        crl_der.length=crl.size();
        params.revocation_mode=HX509_REVOCATION_MODE_CRL;
        params.crls=&crl_der;
        params.crl_count=1;
    }
    return hx509_path_validate(leaf.data(),leaf.size(),NULL,0,&params);
}

static bool x509_test_check_crl_at(const x509_test_blob_t *leaf_blob,const x509_test_blob_t *anchor_blob,const x509_test_blob_t *crl_blob,int64_t validation_time,bool expected_result,bool expected_revoked)
{
    std::vector<uint8_t> leaf;
    std::vector<uint8_t> anchor;
    std::vector<uint8_t> crl;
    if(!x509_test_decode(leaf_blob,leaf) || !x509_test_decode(anchor_blob,anchor) || !x509_test_decode(crl_blob,crl))
    {
        return false;
    }
    hasn1_file_pem_object_t object;
    if(!hasn1_file_pem_parse_object(anchor.data(),anchor.size(),"CERTIFICATE",&object,NULL,NULL)
            || (object.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
    {
        return false;
    }
    bool revoked=false;
    bool result=hx509_certificate_check_crl_at(leaf.data(),leaf.size(),crl.data(),crl.size(),
                object.data.certificate.subject_public_key_info.data,
                object.data.certificate.subject_public_key_info.length,
                validation_time,&revoked);
    return (result==expected_result) && (revoked==expected_revoked);
}

static bool x509_test_name_constraints_unit(void)
{
    bool ok=true;
    {
        size_t nc_len=sizeof(nc_ip_permit);
        size_t san_ok_len=sizeof(san_ip_ok);
        size_t san_bad_len=sizeof(san_ip_bad);
        bool in_range=hasn1_x509_name_constraints_check_ex(nc_ip_permit,nc_len,san_ip_ok,san_ok_len,NULL,0);
        bool out_range=hasn1_x509_name_constraints_check_ex(nc_ip_permit,nc_len,san_ip_bad,san_bad_len,NULL,0);
        printf("hcrypto x509 nc unit: ip in=%d out=%d\r\n",(int)in_range,(int)out_range);
        ok=in_range && (!out_range) && ok;
    }
    {
        size_t nc_len=sizeof(nc_ip_exclude);
        size_t san_bad_len=sizeof(san_ip_bad);
        bool excluded=hasn1_x509_name_constraints_check_ex(nc_ip_exclude,nc_len,san_ip_bad,san_bad_len,NULL,0);
        printf("hcrypto x509 nc unit: ip excluded=%d\r\n",(int)excluded);
        ok=(!excluded) && ok;
    }
    {
        size_t nc_len=sizeof(nc_dns);
        size_t ok_len=sizeof(subject_cn_ok);
        size_t bad_len=sizeof(subject_cn_bad);
        bool subject_ok=hasn1_x509_name_constraints_check_ex(nc_dns,nc_len,NULL,0,subject_cn_ok,ok_len);
        bool subject_bad=hasn1_x509_name_constraints_check_ex(nc_dns,nc_len,NULL,0,subject_cn_bad,bad_len);
        printf("hcrypto x509 nc unit: subject cn ok=%d bad=%d\r\n",(int)subject_ok,(int)subject_bad);
        ok=subject_ok && (!subject_bad) && ok;
    }
    {
        size_t nc_len=sizeof(nc_dir);
        size_t ok_len=sizeof(subject_dir_ok);
        size_t bad_len=sizeof(subject_dir_bad);
        bool subject_ok=hasn1_x509_name_constraints_check_ex(nc_dir,nc_len,NULL,0,subject_dir_ok,ok_len);
        bool subject_bad=hasn1_x509_name_constraints_check_ex(nc_dir,nc_len,NULL,0,subject_dir_bad,bad_len);
        printf("hcrypto x509 nc unit: subject dir ok=%d bad=%d\r\n",(int)subject_ok,(int)subject_bad);
        ok=subject_ok && (!subject_bad) && ok;
    }
    return ok;
}

int x509_policy_time_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    static const x509_test_blob_t ca={x509_time_ca,x509_time_ca_length};
    static const x509_test_blob_t leaf={x509_time_leaf,x509_time_leaf_length};
    static const x509_test_blob_t crl_ok={x509_time_crl_ok,x509_time_crl_ok_length};
    static const x509_test_blob_t crl_expired={x509_time_crl_expired,x509_time_crl_expired_length};
    static const x509_test_blob_t crl_future={x509_time_crl_future,x509_time_crl_future_length};
    static const int64_t validation_time=(int64_t)1780272000;

    {
        bool valid= x509_test_validate_path(&leaf,&ca,validation_time,&crl_ok)==HX509_PATH_VALIDATION_OK
                    && x509_test_validate_path(&leaf,&ca,validation_time,&crl_expired)==HX509_PATH_VALIDATION_ERROR_REVOCATION_UNKNOWN
                    && x509_test_validate_path(&leaf,&ca,validation_time,&crl_future)==HX509_PATH_VALIDATION_ERROR_REVOCATION_UNKNOWN;
        printf("hcrypto x509 crl time: path valid/expired/future=%d\r\n",(int)valid);
        ok=valid && ok;
    }
    {
        bool direct= x509_test_check_crl_at(&leaf,&ca,&crl_ok,validation_time,true,false)
                     && x509_test_check_crl_at(&leaf,&ca,&crl_expired,validation_time,false,false)
                     && x509_test_check_crl_at(&leaf,&ca,&crl_future,validation_time,false,false)
                     && x509_test_check_crl_at(&leaf,&ca,&crl_ok,(int64_t)1623024000,true,false);
        printf("hcrypto x509 crl time: direct=%d\r\n",(int)direct);
        ok=direct && ok;
    }
    {
        static const x509_test_blob_t dns_ca={x509_dns_ca,x509_dns_ca_length};
        static const x509_test_blob_t dns_leaf_ok={x509_dns_leaf_ok,x509_dns_leaf_ok_length};
        static const x509_test_blob_t dns_leaf_bad={x509_dns_leaf_bad,x509_dns_leaf_bad_length};
        static const x509_test_blob_t dns_leaf_san_ok={x509_dns_leaf_san_ok,x509_dns_leaf_san_ok_length};
        bool valid= x509_test_validate_path(&dns_leaf_ok,&dns_ca,validation_time,NULL)==HX509_PATH_VALIDATION_OK
                    && x509_test_validate_path(&dns_leaf_san_ok,&dns_ca,validation_time,NULL)==HX509_PATH_VALIDATION_OK
                    && x509_test_validate_path(&dns_leaf_bad,&dns_ca,validation_time,NULL)==HX509_PATH_VALIDATION_ERROR_NAME_CONSTRAINTS;
        printf("hcrypto x509 nc: path dns=%d\r\n",(int)valid);
        ok=valid && ok;
    }
    {
        static const x509_test_blob_t ip_ca={x509_ip_ca,x509_ip_ca_length};
        static const x509_test_blob_t ip_leaf_ok={x509_ip_leaf_ok,x509_ip_leaf_ok_length};
        static const x509_test_blob_t ip_leaf_bad={x509_ip_leaf_bad,x509_ip_leaf_bad_length};
        bool valid= x509_test_validate_path(&ip_leaf_ok,&ip_ca,validation_time,NULL)==HX509_PATH_VALIDATION_OK
                    && x509_test_validate_path(&ip_leaf_bad,&ip_ca,validation_time,NULL)==HX509_PATH_VALIDATION_ERROR_NAME_CONSTRAINTS;
        printf("hcrypto x509 nc: path ip=%d\r\n",(int)valid);
        ok=valid && ok;
    }
    {
        static const x509_test_blob_t othername_leaf={bad_othername_namec,bad_othername_namec_length};
        static const x509_test_blob_t othername_inter={bad_othername_namec_inter,bad_othername_namec_inter_length};
        std::vector<uint8_t> leaf_der;
        std::vector<uint8_t> inter_der;
        bool unit=x509_test_decode(&othername_leaf,leaf_der) && x509_test_decode(&othername_inter,inter_der)
                  && hx509_certificate_name_constraints_check(leaf_der.data(),leaf_der.size(),inter_der.data(),inter_der.size());
        bool path= x509_test_validate_path(&othername_leaf,&othername_inter,(int64_t)1623024000,NULL)==HX509_PATH_VALIDATION_OK;
        printf("hcrypto x509 nc: othername unit=%d path=%d\r\n",(int)unit,(int)path);
        ok=unit && path && ok;
    }
    ok=x509_test_name_constraints_unit() && ok;
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return x509_policy_time_test(argc,argv);
}
