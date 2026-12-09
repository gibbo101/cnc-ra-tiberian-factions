#ifndef TF_BUILD_H
#define TF_BUILD_H

// TF_DEV_BUILD 1 compiles in the dev cheats and diagnostic logs, the cheats on unless Documents/CnCRemastered/
// tf_dev_off.flag exists (TF_Dev_Cheats). package-for-workshop.sh builds with 0, so releases carry neither.
#ifndef TF_DEV_BUILD
#define TF_DEV_BUILD 1
#endif

// TF_BETA_BUILD 1 is the beta Workshop item's build (package-for-workshop.sh --beta): a release build that keeps the
// logs of the features in test, today the online log (docs/beta-channel.md).
#ifndef TF_BETA_BUILD
#define TF_BETA_BUILD 0
#endif

#endif
