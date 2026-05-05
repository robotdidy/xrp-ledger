#include <test/jtx.h>
#include <test/jtx/Env.h>
#include <test/jtx/mpt.h>
#include <xrpl/protocol/Feature.h>
#include <xrpl/protocol/jss.h>
#include <xrpl/protocol/STTx.h>
#include <xrpl/protocol/ErrorCodes.h>

namespace xrpl {
namespace test {

struct ConvertVersionBug_test : public beast::unit_test::suite
{
    void
    testVersionBug(FeatureBitset features)
    {
        testcase("ConvertVersionBug");
        using namespace jtx;

        Env env(*this, features);
        Account const alice{"alice"};
        Account const bob{"bob"};
        env.fund(XRP(10000), alice, bob);

        // Create MPT Issuance with Confidential support
        MPTTester mptAlice(
            env,
            alice,
            {.holders = {bob},
             .keys = MPTKeys{
                 .issuerKeys = true,
             }});
        mptAlice.create(
            {.ownerCount = 1,
             .holderCount = 0,
             .flags = tfMPTCanConfidentialAmount | tfMPTCanTransfer});

        env.close();

        // 1. Bob authorizes and receives regular MPTs
        mptAlice.authorize(bob);
        mptAlice.pay(alice, bob, 5000);
        env.close();

        // 2. Bob registers a key and converts some MPTs to Confidential
        auto bobHolderKeys = mptAlice.registerKeys(bob, true);
        auto const convertAmt1 = 1000;
        mptAlice.convert(bob, bobHolderKeys, convertAmt1);
        env.close();

        // Verify version is 0 after first convert
        auto const sleBobMpt1 = env.le(keylet::mptoken(mptAlice.issuanceID(), bob));
        BEAST_EXPECT(sleBobMpt1);
        BEAST_EXPECT(sleBobMpt1->isFieldPresent(sfConfidentialBalanceVersion));
        BEAST_EXPECT((*sleBobMpt1)[sfConfidentialBalanceVersion] == 0);

        // 3. Bob converts MORE MPTs to Confidential
        // This triggers Case 1 in ConfidentialMPTConvert::doApply which adds to existing balances
        // BUG: This should increment sfConfidentialBalanceVersion but it does not
        auto const convertAmt2 = 2000;
        mptAlice.convert(bob, bobHolderKeys, convertAmt2);
        env.close();

        // Verify version is STILL 0 (This proves the bug)
        auto const sleBobMpt2 = env.le(keylet::mptoken(mptAlice.issuanceID(), bob));
        BEAST_EXPECT(sleBobMpt2);
        BEAST_EXPECT(sleBobMpt2->isFieldPresent(sfConfidentialBalanceVersion));
        // The test passes if the bug exists (version is not incremented)
        BEAST_EXPECT((*sleBobMpt2)[sfConfidentialBalanceVersion] == 0);
    }

    void
    run() override
    {
        using namespace jtx;
        auto const features =
            supported_amendments() | featureMPTokensV1 | featureConfidentialMPTokens;
        testVersionBug(features);
    }
};

BEAST_DEFINE_TESTSUITE(ConvertVersionBug, tx, xrpl);

}  // namespace test
}  // namespace xrpl
