// Ward — VA outreach server (CKKS)
//
// Vendor model on Fog:
//   score = 3*missed + 4*er + 1*meds + 0.05*age
// Features arrive encrypted. Weights are plaintext constants on this side.
//
// Usage: ./ward_server [key_dir]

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
        "ward_server", "1.0", "CKKS VA outreach score — FHETCH trace");
    niobium::compiler().set_build_info(__FILE__, __LINE__, __TIMESTAMP__);

    niobium::Compiler::CacheParameters params;
    params.push_back({"workload", "ckks_ward_outreach"});
    niobium::compiler().cache_parameters(params);

    std::string keyDir = "ward_keys";
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg.find("--") != 0) {
            keyDir = arg;
            break;
        }
    }

    std::cout << "=== Ward — Server (Fog outreach score) ===" << std::endl;
    std::cout << "Loading from: " << keyDir << std::endl;

    CryptoContext<DCRTPoly> cc;
    if (!Serial::DeserializeFromFile(keyDir + "/cc.bin", cc, SerType::BINARY))
        throw std::runtime_error("Failed to load crypto context");

    std::cout << "Ring dimension: " << cc->GetRingDimension() << std::endl;

    Ciphertext<DCRTPoly> ct_missed, ct_er, ct_meds, ct_age;
    if (!Serial::DeserializeFromFile(keyDir + "/ct_missed.bin", ct_missed, SerType::BINARY))
        throw std::runtime_error("Failed to load ct_missed");
    if (!Serial::DeserializeFromFile(keyDir + "/ct_er.bin", ct_er, SerType::BINARY))
        throw std::runtime_error("Failed to load ct_er");
    if (!Serial::DeserializeFromFile(keyDir + "/ct_meds.bin", ct_meds, SerType::BINARY))
        throw std::runtime_error("Failed to load ct_meds");
    if (!Serial::DeserializeFromFile(keyDir + "/ct_age.bin", ct_age, SerType::BINARY))
        throw std::runtime_error("Failed to load ct_age");

    {
        std::ifstream mkStream(keyDir + "/mk.bin", std::ios::in | std::ios::binary);
        if (mkStream.is_open()) {
            if (!cc->DeserializeEvalMultKey(mkStream, SerType::BINARY))
                throw std::runtime_error("Failed to load eval mult key");
        }
    }

    niobium::compiler().capture_crypto_context(cc);
    niobium::compiler().tag_input("ct_missed", ct_missed);
    niobium::compiler().tag_input("ct_er", ct_er);
    niobium::compiler().tag_input("ct_meds", ct_meds);
    niobium::compiler().tag_input("ct_age", ct_age);
    niobium::compiler().tag_keys(cc);

    if (!niobium::compiler().is_cache_valid()) {
        const bool hollow = niobium::compiler().is_hollow_mode();
        std::cout << "\n--- Recording outreach score ("
                  << (hollow ? "hollow" : "real") << " mode) ---" << std::endl;
        niobium::compiler().enable_hollow_mode(hollow);
        niobium::compiler().start();

        // Vendor weights (plaintext). Features stay encrypted.
        auto t_missed = cc->EvalMult(ct_missed, 3.0);
        auto t_er = cc->EvalMult(ct_er, 4.0);
        auto t_meds = cc->EvalMult(ct_meds, 1.0);
        auto t_age = cc->EvalMult(ct_age, 0.05);
        auto partial = cc->EvalAdd(cc->EvalAdd(t_missed, t_er),
                                   cc->EvalAdd(t_meds, t_age));
        auto ct_result = cc->Compress(partial, 1);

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
