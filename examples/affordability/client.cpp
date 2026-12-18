// Landlord pre-qual — client (CKKS)
//
// Encrypts annual rent and 1/income so the Fog only multiplies ciphertexts.
// The ratio rent*12/income is recovered after decrypt. Salary never leaves
// this process in the clear.
//
// Usage: ./afford_client [output_dir [income [rent [ring_dim]]]]
//   income = annual salary, rent = monthly rent
//   Defaults: afford_keys, 92000, 3100, 65536

#include "openfhe.h"

#include <filesystem>
#include <fstream>
#include <iostream>

#include "ciphertext-ser.h"
#include "cryptocontext-ser.h"
#include "key/key-ser.h"
#include "scheme/ckksrns/ckksrns-ser.h"

using namespace lbcrypto;

namespace {

CryptoContext<DCRTPoly> LoadOrCreateContext(
    const std::string& dir, uint32_t ring_dim, PublicKey<DCRTPoly>& publicKey) {
    const bool keysExist =
        std::filesystem::exists(dir + "/cc.bin") &&
        std::filesystem::exists(dir + "/pk.bin") &&
        std::filesystem::exists(dir + "/sk.bin") &&
        std::filesystem::exists(dir + "/mk.bin");

    if (keysExist) {
        CryptoContext<DCRTPoly> cc;
        if (!Serial::DeserializeFromFile(dir + "/cc.bin", cc, SerType::BINARY))
            throw std::runtime_error("Failed to load crypto context");
        if (!Serial::DeserializeFromFile(dir + "/pk.bin", publicKey, SerType::BINARY))
            throw std::runtime_error("Failed to load public key");
        std::cout << "Reusing keys in " << dir << "/" << std::endl;
        std::cout << "Ring dimension: " << cc->GetRingDimension() << std::endl;
        return cc;
    }

    CCParams<CryptoContextCKKSRNS> parameters;
    parameters.SetSecurityLevel(HEStd_NotSet);
    parameters.SetRingDim(ring_dim);
    parameters.SetMultiplicativeDepth(1);
    parameters.SetScalingModSize(42);
    parameters.SetFirstModSize(57);
    parameters.SetScalingTechnique(FLEXIBLEAUTO);

    CryptoContext<DCRTPoly> cc = GenCryptoContext(parameters);
    cc->Enable(PKE);
    cc->Enable(KEYSWITCH);
    cc->Enable(LEVELEDSHE);
    cc->Enable(ADVANCEDSHE);

    std::cout << "Generating keys (ring dimension " << cc->GetRingDimension()
              << ")..." << std::endl;

    auto keyPair = cc->KeyGen();
    cc->EvalMultKeyGen(keyPair.secretKey);
    publicKey = keyPair.publicKey;

    if (!Serial::SerializeToFile(dir + "/cc.bin", cc, SerType::BINARY))
        throw std::runtime_error("Failed to serialize crypto context");
    if (!Serial::SerializeToFile(dir + "/pk.bin", keyPair.publicKey, SerType::BINARY))
        throw std::runtime_error("Failed to serialize public key");
    if (!Serial::SerializeToFile(dir + "/sk.bin", keyPair.secretKey, SerType::BINARY))
        throw std::runtime_error("Failed to serialize secret key");

    std::ofstream mkStream(dir + "/mk.bin", std::ios::out | std::ios::binary);
    if (!mkStream.is_open() || !cc->SerializeEvalMultKey(mkStream, SerType::BINARY))
        throw std::runtime_error("Failed to serialize eval mult key");

    std::cout << "Keys written to " << dir << "/" << std::endl;
    return cc;
}

}  // namespace

int main(int argc, char* argv[]) {
    std::string outputDir = "afford_keys";
    double income = 92000.0;
    double rent = 3100.0;
    uint32_t ring_dim = 65536;

    if (argc > 1) outputDir = argv[1];
    if (argc > 2) income = std::stod(argv[2]);
    if (argc > 3) rent = std::stod(argv[3]);
    if (argc > 4) ring_dim = static_cast<uint32_t>(std::stoul(argv[4]));

    if (income <= 0.0)
        throw std::runtime_error("income must be > 0");
    if (rent < 0.0)
        throw std::runtime_error("rent must be >= 0");

    const double annual_rent = rent * 12.0;
    const double inv_income = 1.0 / income;

    std::cout << "=== Threshold — Client (encrypt salary) ===" << std::endl;
    std::cout << "Output directory: " << outputDir << std::endl;
    std::cout << "Encrypting annual rent and 1/income (income stays local)"
              << std::endl;

    std::filesystem::create_directories(outputDir);

    PublicKey<DCRTPoly> publicKey;
    auto cc = LoadOrCreateContext(outputDir, ring_dim, publicKey);

    auto pt_rent = cc->MakeCKKSPackedPlaintext(std::vector<double>{annual_rent});
    auto pt_inv = cc->MakeCKKSPackedPlaintext(std::vector<double>{inv_income});
    auto ct_rent = cc->Encrypt(publicKey, pt_rent);
    auto ct_inv = cc->Encrypt(publicKey, pt_inv);

    if (!Serial::SerializeToFile(outputDir + "/ct_a.bin", ct_rent, SerType::BINARY))
        throw std::runtime_error("Failed to serialize ciphertext a");
    if (!Serial::SerializeToFile(outputDir + "/ct_b.bin", ct_inv, SerType::BINARY))
        throw std::runtime_error("Failed to serialize ciphertext b");

    std::ofstream valStream(outputDir + "/values.txt");
    valStream << income << " " << rent << " " << annual_rent << " " << inv_income
              << std::endl;

    std::cout << "Client complete. Ciphertexts written to " << outputDir << "/"
              << std::endl;
    return 0;
}
