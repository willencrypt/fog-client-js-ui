// Ward — VA outreach client (CKKS)
//
// Encrypts four clinical features after a missed appointment. The vendor
// model weights stay on the server; Fog never sees these numbers in the clear.
//
// Usage: ./ward_client [output_dir [missed [er [meds [age [ring_dim]]]]]]
//   Defaults: ward_keys, 2, 1, 5, 68, 65536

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

Ciphertext<DCRTPoly> EncryptScalar(
    const CryptoContext<DCRTPoly>& cc,
    const PublicKey<DCRTPoly>& publicKey,
    double value) {
    auto pt = cc->MakeCKKSPackedPlaintext(std::vector<double>{value});
    return cc->Encrypt(publicKey, pt);
}

}  // namespace

int main(int argc, char* argv[]) {
    std::string outputDir = "ward_keys";
    double missed = 2.0;
    double er = 1.0;
    double meds = 5.0;
    double age = 68.0;
    uint32_t ring_dim = 65536;

    if (argc > 1) outputDir = argv[1];
    if (argc > 2) missed = std::stod(argv[2]);
    if (argc > 3) er = std::stod(argv[3]);
    if (argc > 4) meds = std::stod(argv[4]);
    if (argc > 5) age = std::stod(argv[5]);
    if (argc > 6) ring_dim = static_cast<uint32_t>(std::stoul(argv[6]));

    if (missed < 0.0 || er < 0.0 || meds < 0.0 || age <= 0.0)
        throw std::runtime_error("features must be non-negative (age > 0)");

    std::cout << "=== Ward — Client (encrypt features) ===" << std::endl;
    std::cout << "Output directory: " << outputDir << std::endl;
    std::cout << "missed=" << missed << " er=" << er << " meds=" << meds
              << " age=" << age << std::endl;

    std::filesystem::create_directories(outputDir);

    PublicKey<DCRTPoly> publicKey;
    auto cc = LoadOrCreateContext(outputDir, ring_dim, publicKey);

    auto ct_missed = EncryptScalar(cc, publicKey, missed);
    auto ct_er = EncryptScalar(cc, publicKey, er);
    auto ct_meds = EncryptScalar(cc, publicKey, meds);
    auto ct_age = EncryptScalar(cc, publicKey, age);

    if (!Serial::SerializeToFile(outputDir + "/ct_missed.bin", ct_missed, SerType::BINARY))
        throw std::runtime_error("Failed to serialize ct_missed");
    if (!Serial::SerializeToFile(outputDir + "/ct_er.bin", ct_er, SerType::BINARY))
        throw std::runtime_error("Failed to serialize ct_er");
    if (!Serial::SerializeToFile(outputDir + "/ct_meds.bin", ct_meds, SerType::BINARY))
        throw std::runtime_error("Failed to serialize ct_meds");
    if (!Serial::SerializeToFile(outputDir + "/ct_age.bin", ct_age, SerType::BINARY))
        throw std::runtime_error("Failed to serialize ct_age");

    std::ofstream valStream(outputDir + "/values.txt");
    valStream << missed << " " << er << " " << meds << " " << age << std::endl;

    std::cout << "Client complete. Ciphertexts written to " << outputDir << "/"
              << std::endl;
    return 0;
}
