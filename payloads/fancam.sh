# fancam: the S25 Ultra's Media Context Analyzer (One UI 9, the same Android 17 build as the S23's), unmodified.
# The engine opens its models as /system/etc/mediacontextanalyzer/<Detection|Keyword|Locator|Pose|Reid>.dlc; on the
# S25 those are symlinks to the dated files, here they are the files themselves (mca/).
# -2: PR #70's fancam payload (S24 libraries, placeholder models) is fancam-S918WVLU8GZIF.tar.gz; this is another one
PAYLOAD=fancam-S918WVLU8GZIF-2.tar.gz
INPUTS="S938B/libmediacontextanalyzer.so S938B/libcontextanalyzer_jni.media.samsung.so
S938B/libauto-reframing-arm64-v8a.so S938B/libvideo-highlight-arm64-v8a.so
S938B/07-03_Video_HumanPetDetection_v2.0.1_SM8750_SNPE233.dlc S938B/07-04_Video_HumanPetPose_v3.1.1_SM8750_SNPE233.dlc
S938B/07-05_Video_KeywordClassification_v1.1.1_SM8750_SNPE233.dlc S938B/07-21_Video_ReframingTargetLocator_v0.1.0_SM8750_SNPE233.dlc
S938B/07-22_Video_ReframingReID_v0.2.3_SM8750_SNPE233.dlc"
build() {
  for l in libmediacontextanalyzer.so libcontextanalyzer_jni.media.samsung.so libauto-reframing-arm64-v8a.so libvideo-highlight-arm64-v8a.so; do
    put S938B/$l $l
  done
  put S938B/07-03_Video_HumanPetDetection_v2.0.1_SM8750_SNPE233.dlc mca/Detection.dlc
  put S938B/07-04_Video_HumanPetPose_v3.1.1_SM8750_SNPE233.dlc mca/Pose.dlc
  put S938B/07-05_Video_KeywordClassification_v1.1.1_SM8750_SNPE233.dlc mca/Keyword.dlc
  put S938B/07-21_Video_ReframingTargetLocator_v0.1.0_SM8750_SNPE233.dlc mca/Locator.dlc
  put S938B/07-22_Video_ReframingReID_v0.2.3_SM8750_SNPE233.dlc mca/Reid.dlc
}
