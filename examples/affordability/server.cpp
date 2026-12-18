// Landlord pre-qual — server (CKKS)
//
// Multiplies Enc(annual rent) * Enc(1/income) on the Fog. Same shape as the
// bundled multiply example: record a hollow trace, replay on --target=FOG.
//
// Usage: ./afford_server [key_dir]

#include "openfhe.h"
#include "niobium/compiler.h"

#include "ciphertext-ser.h"
#include "cryptocontext-ser.h"
#include "key/key-ser.h"
#include "scheme/ckksrns/ckksrns-ser.h"

using namespace lbcrypto;

int main(int argc, char* argv[]) {
    niobium::compiler().init(argc, argv);
    niobium::compiler().set_program_info(
        "afford_server", "1.0", "CKKS rent-to-income — FHETCH trace");
    niobium::compiler().set_build_info(__FILE__, __LINE__, __TIMESTAMP__);

    niobium::Compiler::CacheParameters params;
    params.push_back({"workload", "ckks_affordability"});
    niobium::compiler().cache_parameters(params);

    std::string keyDir = "afford_keys";
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg.find("--") != 0) {
            keyDir = arg;
            break;
        }
    }

    std::cout << "=== Threshold — Server (Fog score) ===" << std::endl;
    std::cout << "Loading from: " << keyDir << std::endl;

    CryptoContext<DCRTPoly> cc;
    if (!Serial::DeserializeFromFile(keyDir + "/cc.bin", cc, SerType::BINARY))
        throw std::runtime_error("Failed to load crypto context");

    std::cout << "Ring dimension: " << cc->GetRingDimension() << std::endl;

    Ciphertext<DCRTPoly> ct_a, ct_b;
    if (!Serial::DeserializeFromFile(keyDir + "/ct_a.bin", ct_a, SerType::BINARY))
        throw std::runtime_error("Failed to load ciphertext a");
    if (!Serial::DeserializeFromFile(keyDir + "/ct_b.bin", ct_b, SerType::BINARY))
        throw std::runtime_error("Failed to load ciphertext b");

    {
        std::ifstream mkStream(keyDir + "/mk.bin", std::ios::in | std::ios::binary);
        if (mkStream.is_open()) {
            if (!cc->DeserializeEvalMultKey(mkStream, SerType::BINARY))
                throw std::runtime_error("Failed to load eval mult key");
        }
    }

    niobium::compiler().capture_crypto_context(cc);
    niobium::compiler().tag_input("ct_a", ct_a);
    niobium::compiler().tag_input("ct_b", ct_b);
    niobium::compiler().tag_keys(cc);

    if (!niobium::compiler().is_cache_valid()) {
        const bool hollow = niobium::compiler().is_hollow_mode();
        std::cout << "\n--- Recording EvalMult ("
                  << (hollow ? "hollow" : "real") << " mode) ---" << std::endl;
        niobium::compiler().enable_hollow_mode(hollow);
        niobium::compiler().start();

        auto ct_result = cc->Compress(cc->EvalMult(ct_a, ct_b), 1);

        niobium::compiler().probe("result", ct_result);
        niobium::compiler().stop();
        niobium::compiler().enable_hollow_mode(false);
    }

    std::cout << "\n--- Replay ---" << std::endl;
    if (!niobium::compiler().replay()) {
        std::cerr << "[ERROR] Replay failed" << std::endl;
        return 1;
    }

    Ciphertext<DCRTPoly> ct_result;
    if (!niobium::compiler().result(cc, "result", ct_result)) {
        std::cerr << "[ERROR] Could not retrieve result" << std::endl;
        return 1;
    }
    if (!Serial::SerializeToFile(keyDir + "/ct_result.bin", ct_result, SerType::BINARY)) {
        std::cerr << "[ERROR] Failed to serialize result ciphertext" << std::endl;
        return 1;
    }
    std::cout << "Result ciphertext written to " << keyDir << "/ct_result.bin"
              << std::endl;
    return 0;
}
