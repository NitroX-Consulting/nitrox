# The step-1 build profile (-DNITROX_PROFILE=step1): the first public release.
#
# Curves (IBOR, OIS, inflation), swaps and their cancellation tables, portfolio
# PV and shape risk, and the Excel add-in for those functions only. The library
# list is the include closure of the step-1 add-in bodies. It is also the source
# list scripts/extract_step1 ships, so the build and the extraction cannot
# drift. ALGLIB is built separately, as nitrox_alglib.

set(NITROX_STEP1_CORE_SOURCES
    CommonSources/Implementation/Matrix.cpp
    CommonSources/Implementation/NXDiscountLoc_NxCalibBond.cpp
    CommonSources/Implementation/NX_CcyIndexes_NxCcyIndexes.cpp
    CommonSources/Implementation/NX_Datas_NxIborData.cpp
    CommonSources/Implementation/NX_Datas_NxIndexData.cpp
    CommonSources/Implementation/NX_Datas_NxInflationData.cpp
    CommonSources/Implementation/NX_Datas_NxOisData.cpp
    CommonSources/Implementation/NX_Datas_NxSr3Future.cpp
    CommonSources/Implementation/NX_Date.cpp
    CommonSources/Implementation/NX_DiscountGlob_NxDiscountGlob.cpp
    CommonSources/Implementation/NX_DiscountLoc_NxDiracs.cpp
    CommonSources/Implementation/NX_DiscountLoc_NxDiscountLoc.cpp
    CommonSources/Implementation/NX_DiscountLoc_NxIborShape.cpp
    CommonSources/Implementation/NX_DiscountLoc_NxOisShape.cpp
    CommonSources/Implementation/NX_DiscountLoc_NxZcCurve.cpp
    CommonSources/Implementation/NX_DiscountLoc_ZcCurve.cpp
    CommonSources/Implementation/NX_Holidays.cpp
    CommonSources/Implementation/NX_IndecLoc_NxInflationIndex.cpp
    CommonSources/Implementation/NX_IndexGlob_NxIndexGlob.cpp
    CommonSources/Implementation/NX_IndexLoc_NxIborIndex.cpp
    CommonSources/Implementation/NX_IndexLoc_NxOisIndex.cpp
    CommonSources/Implementation/NX_IndexLoc__Abstract.cpp
    CommonSources/Implementation/NX_Params_NxCcyCurvesParam.cpp
    CommonSources/Implementation/NX_Params_NxIndexParam.cpp
    CommonSources/Implementation/NX_Params_NxIrOptionParam.cpp
    CommonSources/Implementation/NX_Params_NxMarketParam.cpp
    CommonSources/Implementation/NX_Portfolio.cpp
    CommonSources/Implementation/NX_SwapLegPricer_NxSwapLegPricer.cpp
    CommonSources/Implementation/NX_SwapLeg_NxSwapLeg.cpp
    CommonSources/Implementation/NX_SwapPricer_NxSwapPricer.cpp
    CommonSources/Implementation/NX_Swap_NxSwap.cpp
    CommonSources/Implementation/NX_ZcCurve_NxHaganWest.cpp
    CommonSources/Implementation/SmartVector.cpp
    CommonSources/Implementation/Spline.cpp
)

set(NITROX_STEP1_ADAPTER_SOURCES
    NitroxXll/NitroX/generated_step1/nx_adapters_NitroX.gen.cpp
    NitroxXll/NitroX/generated_step1/nx_adapters_NitroxCurves.gen.cpp
    NitroxXll/NitroX/generated_step1/nx_adapters_NitroxDates.gen.cpp
    NitroxXll/NitroX/generated_step1/nx_adapters_NitroxParams.gen.cpp
    NitroxXll/NitroX/generated_step1/nx_adapters_NitroxPortfolios.gen.cpp
    NitroxXll/NitroX/generated_step1/nx_adapters_NitroxSwaps.gen.cpp
    NitroxXll/NitroX/generated_step1/nx_adapters_NitroxSwapsCancellation.gen.cpp
    NitroxXll/NitroX/generated_step1/nx_registrations.gen.cpp
    NitroxXll/NitroX/impl/nx_impl_NitroX.cpp
    NitroxXll/NitroX/impl/nx_impl_NitroxCurves.cpp
    NitroxXll/NitroX/impl/nx_impl_NitroxFutures.cpp
    NitroxXll/NitroX/impl/nx_impl_NitroxDates.cpp
    NitroxXll/NitroX/impl/nx_impl_NitroxParams.cpp
    NitroxXll/NitroX/impl/nx_impl_NitroxPortfolios.cpp
    NitroxXll/NitroX/impl/nx_impl_NitroxPortfolios_step1.cpp
    NitroxXll/NitroX/impl/nx_impl_NitroxSwaps.cpp
    NitroxXll/NitroX/impl/nx_impl_NitroxSwapsCancellation.cpp
)

# Tests that exercise only step-1 code.
set(NITROX_STEP1_TESTS
    test_bootstrap
    test_bootstrap_ois
    test_date_weekday
    test_daycounts
    test_error_type
    test_fracodes
    test_haganwest
    test_holidays
    test_handle_table
    test_harness
    test_inflation_seasonality
    test_nx_error
    test_nx_value
    test_ois_index_rate
    test_pillar_rules
    test_pvpaths
    test_schedule
    test_seasonality_estimator
    test_sr3_future
    test_stringtools
    test_swap_accreting_pricer
    test_swapleg
    test_edge_inputs
    test_xll_curves
    test_xll_dates
    test_xll_ois
    test_xll_portfolios
    test_xll_swaps
    test_xll_swapscancellation
    test_xll_tools
    test_xll_workbook_replay
    test_xll_zcis
)
