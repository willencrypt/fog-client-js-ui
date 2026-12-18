// Landlord pre-qual — decrypt
//
// Opens the Fog result locally with the secret key. Prints a machine line
// the JS client can parse; the 30% pass/fail cut happens in JavaScript.
//
// Usage: ./afford_decrypt [key_dir]

#include "openfhe.h"

#include <fstream>
#include <iomanip>
#include <iostream>

#include "ciphertext-ser.h"
#include "cryptocontext-ser.h"
#include "key/key-ser.h"
#include "scheme/ckksrns/ckksrns-ser.h"

using namespace lbcrypto;

int main(int argc, char* argv[]) {
    std::string keyDir = "afford_keys";
    if (argc > 1) keyDir = argv[1];

    std::cout << "=== Threshold — Decrypt (local) ===" << std::endl;

    CryptoContext<DCRTPoly> cc;
    if (!Serial::DeserializeFromFile(keyDir + "/cc.bin", cc, SerType::BINARY))
        throw std::runtime_error("Failed to load crypto context");

    PrivateKey<DCRTPoly> secretKey;
    if (!Serial::DeserializeFromFile(keyDir + "/sk.bin", secretKey, SerType::BINARY))
        throw std::runtime_error("Failed to load secret key");

    Ciphertext<DCRTPoly> ct_result;
    if (!Serial::DeserializeFromFile(keyDir + "/ct_result.bin", ct_result, SerType::BINARY))
        throw std::runtime_error("Failed to load result ciphertext");

    double income = 0, rent = 0;
    {
        std::ifstream valStream(keyDir + "/values.txt");
        if (!valStream.is_open())
            throw std::runtime_error("Failed to load values.txt");
        valStream >> income >> rent;
    }

    Plaintext pt_result;
    cc->Decrypt(secretKey, ct_result, &pt_result);
    pt_result->SetLength(1);
    const double score = pt_result->GetRealPackedValue()[0];

    std::cout << "Rent-to-income: " << score << std::endl;
    std::cout << std::setprecision(10) << "FOG_RESULT: {\"score\":" << score
              << ",\"income\":" << income << ",\"rent\":" << rent << "}"
              << std::endl;
    return 0;
}
