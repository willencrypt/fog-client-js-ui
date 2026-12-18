// Ward — VA outreach decrypt
//
// Opens the Fog score locally. JS turns the number into callback / routine.
//
// Usage: ./ward_decrypt [key_dir]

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
    std::string keyDir = "ward_keys";
    if (argc > 1) keyDir = argv[1];

    std::cout << "=== Ward — Decrypt (local) ===" << std::endl;

    CryptoContext<DCRTPoly> cc;
    if (!Serial::DeserializeFromFile(keyDir + "/cc.bin", cc, SerType::BINARY))
        throw std::runtime_error("Failed to load crypto context");

    PrivateKey<DCRTPoly> secretKey;
    if (!Serial::DeserializeFromFile(keyDir + "/sk.bin", secretKey, SerType::BINARY))
        throw std::runtime_error("Failed to load secret key");

    Ciphertext<DCRTPoly> ct_result;
    if (!Serial::DeserializeFromFile(keyDir + "/ct_result.bin", ct_result, SerType::BINARY))
        throw std::runtime_error("Failed to load result ciphertext");

    double missed = 0, er = 0, meds = 0, age = 0;
    {
        std::ifstream valStream(keyDir + "/values.txt");
        if (!valStream.is_open())
            throw std::runtime_error("Failed to load values.txt");
        valStream >> missed >> er >> meds >> age;
    }

    Plaintext pt_result;
    cc->Decrypt(secretKey, ct_result, &pt_result);
    pt_result->SetLength(1);
    const double score = pt_result->GetRealPackedValue()[0];

    std::cout << "Outreach score: " << score << std::endl;
    std::cout << std::setprecision(10)
              << "FOG_RESULT: {\"score\":" << score
              << ",\"missed\":" << missed
              << ",\"er\":" << er
              << ",\"meds\":" << meds
              << ",\"age\":" << age << "}"
              << std::endl;
    return 0;
}
