cmake_minimum_required(VERSION 3.19)

project(Hagoromo VERSION 0.1 LANGUAGES CXX C)

# Option for layout test mode
option(HAGOROMO_LAYOUT_TEST "Build with layout test mode" OFF)

add_subdirectory(qtquick)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(RESOUCE_FILES
    app.qrc
    ../lib/lib.qrc
)
if(WIN32)
    list(APPEND RESOUCE_FILES ${CMAKE_CURRENT_SOURCE_DIR}/app.rc)
elseif(APPLE)
    set(MACOSX_BUNDLE_ICON_FILE app.icns)
    set(app_icon_macos "${CMAKE_CURRENT_SOURCE_DIR}/app.icns")
    set_source_files_properties(${app_icon_macos} PROPERTIES
        MACOSX_PACKAGE_LOCATION "Resources")
    list(APPEND RESOUCE_FILES ${app_icon_macos})
endif()
message("App  RESOUCE_FILES=${RESOUCE_FILES}")

find_package(Qt6 REQUIRED COMPONENTS
    Core
    LinguistTools
    Quick
    QuickControls2
)
qt_policy(
    SET QTP0004 NEW
)
qt_standard_project_setup(REQUIRES 6.11)
qt_standard_project_setup(
    I18N_TRANSLATED_LANGUAGES ja
)

qt_add_executable(Hagoromo
    main.cpp
    tools/globalsettings.cpp
    tools/globalsettings.h
    tools/translatorchanger.cpp
    tools/translatorchanger.h
    ${RESOUCE_FILES}
    # for openSSL
    $<$<BOOL:${WIN32}>:${CMAKE_SOURCE_DIR}/3rdparty/openssl/ms/applink.c>
)

set_source_files_properties(qml/data/AdjustedValues.qml
    PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

# Select main QML file based on build mode
if(HAGOROMO_LAYOUT_TEST)
    set(MAIN_QML_FILE qml/layout_test_main.qml)
    message(STATUS "Building with layout test mode: ${MAIN_QML_FILE}")
else()
    set(MAIN_QML_FILE qml/main.qml)
endif()

qt_add_qml_module(Hagoromo
    URI tech.relog.hagoromo
    VERSION 1.0
    RESOURCE_PREFIX /
    QML_FILES
        qml/data/ColumnSettings.qml
        qml/data/AdjustedValues.qml
        qml/data/Account.qml
        qml/parts/ImagePreview.qml
        qml/parts/ListLinkCard.qml
        qml/parts/QuoteRecord.qml
        qml/parts/ProfileTabButton.qml
        qml/parts/KnownFollowersInfo.qml
        qml/parts/AggregatedAvatarImages.qml
        qml/parts/CursorRect.qml
        qml/parts/TagLabel.qml
        qml/parts/StandardDocumentDelegate.qml
        qml/parts/StandardDocumentContent.qml
        qml/parts/PostInformation.qml
        qml/parts/VersionInfomation.qml
        qml/parts/HandleHistoryPopup.qml
        qml/parts/SelectorDelegate.qml
        qml/parts/RealtimeFeedStatus.qml
        qml/parts/ExternalLinkCard.qml
        qml/parts/PinnedIndicator.qml
        qml/parts/BadgeLabel.qml
        qml/parts/PostControls.qml
        qml/parts/Author.qml
        qml/parts/CoverFrame.qml
        qml/parts/PostDelegate.qml
        qml/parts/AvatarImage.qml
        qml/parts/SelfLabelPopup.qml
        qml/parts/AccountList.qml
        qml/parts/HashTagMenu.qml
        qml/parts/ChatNotificationFrame.qml
        qml/parts/NotificationDelegate.qml
        qml/parts/ChatErrorMessage.qml
        qml/parts/VideoFrame.qml
        qml/parts/LabelerComboBox.qml
        qml/parts/ProfileTabBar.qml
        qml/parts/SideBar.qml
        qml/parts/ReactionAuthor.qml
        qml/parts/ReportingOptions.qml
        qml/parts/TagLabelLayout.qml
        qml/parts/LinkLabel.qml
        qml/parts/LinkLabelLayout.qml
        qml/parts/MentionSuggestionView.qml
        qml/parts/AccountLayout.qml
        qml/parts/VerificationInfoPopup.qml
        qml/parts/CursorRectHandle.qml
        qml/parts/ApplicationShortcut.qml
        qml/parts/FeedGeneratorLinkCard.qml
        qml/parts/SkyblurContent.qml
        qml/parts/LongPostContent.qml
        qml/parts/ExternalLinkCardPopup.qml
        qml/parts/LiveIconCover.qml
        qml/parts/PollContent.qml
        qml/parts/PollOptions.qml
        qml/parts/OperationProgressFrame.qml
        qml/parts/OperationProgressManager.qml
        qml/parts/ErrorNotificationFrame.qml
        qml/parts/ErrorNotificationManager.qml
        qml/parts/IconMessage.qml
        qml/dialogs/SelectThreadGateDialog.qml
        qml/dialogs/SearchDialog.qml
        qml/dialogs/AddToListDialog.qml
        qml/dialogs/EditProfileDialog.qml
        qml/dialogs/EditPostDialog.qml
        qml/dialogs/ProfileLinkDialog.qml
        qml/dialogs/MutedListsDialog.qml
        qml/dialogs/AddColumnDialog.qml
        qml/dialogs/DiscoverFeedsDialog.qml
        qml/dialogs/SettingDialog.qml
        qml/dialogs/ReportMessageDialog.qml
        qml/dialogs/ColumnSettingDialog.qml
        qml/dialogs/AddMutedWordDialog.qml
        qml/dialogs/ImageClipDialog.qml
        qml/dialogs/ImageEditDialog.qml
        qml/dialogs/BlockedListsDialog.qml
        qml/dialogs/PostDialog.qml
        qml/dialogs/PostDialogManager.qml
        qml/dialogs/MessageDialog.qml
        qml/dialogs/LoginDialog.qml
        qml/dialogs/LanguageSelectionDialog.qml
        qml/dialogs/ContentFilterSettingDialog.qml
        qml/dialogs/NotificationPreferenceSettingDialog.qml
        qml/dialogs/UpdateActivitySubscriptionDialog.qml
        qml/dialogs/UpdateNotificationDeclarationDialog.qml
        qml/dialogs/AccountDialog.qml
        qml/dialogs/ReportAccountDialog.qml
        qml/dialogs/RealtimeFeedEditorDialog.qml
        qml/dialogs/MutedAccountsDialog.qml
        qml/dialogs/ReportPostDialog.qml
        qml/dialogs/LogViewDialog.qml
        qml/dialogs/BlockedAccountsDialog.qml
        qml/dialogs/AddListDialog.qml
        qml/dialogs/AddPollDialog.qml
        qml/dialogs/SelectDraftDialog.qml
        qml/dialogs/StandardDocumentDialog.qml
        qml/dialogs/DraftConfirmationDialog.qml
        qml/dialogs/MochottConnectDialog.qml
        qml/dialogs/ScheduledPostListDialog.qml
        qml/controls/ComboBoxEx.qml
        qml/controls/IconLabelFrame.qml
        qml/controls/CalendarPicker.qml
        qml/controls/ScheduleDateTimePicker.qml
        qml/controls/MessageBubble.qml
        qml/controls/EmojiPicker.qml
        qml/controls/MenuEx.qml
        qml/controls/ClickableFrame.qml
        qml/controls/ImageWithIndicator.qml
        qml/controls/ImageCropOverlay.qml
        qml/controls/ImageLayerOverlay.qml
        qml/controls/ImageRectEditor.qml
        qml/controls/DragAndDropArea.qml
        qml/controls/IconButton.qml
        qml/controls/MoreButton.qml
        qml/controls/ProgressCircle.qml
        qml/controls/RadioButtonEx.qml
        ${MAIN_QML_FILE}
        qml/compat/GlowC.qml
        qml/compat/SettingsC.qml
        qml/compat/OpacityMaskC.qml
        qml/compat/ColorOverlayC.qml
        qml/view/PostThreadView.qml
        qml/view/ImageFullView.qml
        qml/view/AnyProfileListView.qml
        qml/view/ColumnView.qml
        qml/view/ListsListView.qml
        qml/view/LogTotalListView.qml
        qml/view/ChatMessageListView.qml
        qml/view/ProfileListView.qml
        qml/view/SuggestionProfileListView.qml
        qml/view/FeedGeneratorListView.qml
        qml/view/BlogEntryListView.qml
        qml/view/StandardDocumentListView.qml
        qml/view/ListDetailView.qml
        qml/view/ProfileView.qml
        qml/view/ChatListView.qml
        qml/view/TimelineView.qml
        qml/view/NotificationListView.qml
)

# Qt for iOS sets MACOSX_BUNDLE_GUI_IDENTIFIER automatically since Qt 6.1.
# If you are developing for iOS or macOS you should consider setting an
# explicit, fixed bundle identifier manually though.
set_target_properties(Hagoromo PROPERTIES
#    MACOSX_BUNDLE_GUI_IDENTIFIER com.example.Hagoromo
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

target_link_libraries(Hagoromo PRIVATE
    Qt6::Core
    Qt6::Quick
    Qt6::QuickControls2
    HagoromoLib
    HagoromoGuiLib
)

target_compile_definitions(Hagoromo PRIVATE
    QT_NO_CONTEXTLESS_CONNECT
)

if(CMAKE_BUILD_TYPE STREQUAL "Release")
    target_compile_definitions(Hagoromo PRIVATE
        QT_NO_DEBUG_OUTPUT
    )
    if(HAGOROMO_RELEASE_BUILD)
        target_compile_definitions(Hagoromo PRIVATE HAGOROMO_RELEASE_BUILD)
    endif()
endif()

if(HAGOROMO_LAYOUT_TEST)
    target_compile_definitions(Hagoromo PRIVATE HAGOROMO_LAYOUT_TEST)
endif()

qt_add_translations(Hagoromo
    QT_TRANSLATION_CATALOGS qtbase)

include(GNUInstallDirs)
install(TARGETS Hagoromo
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

# Linuxのリリースビルドでは、install時にQtのランタイム(ライブラリ・プラグイン・QMLモジュール)を収集する
# (Windowsはwindeployqt、macOSはmacdeployqtをスクリプトから直接実行している)
#  - QMLモジュールはqmlimportscannerの解析結果から収集し、未使用のControlsスタイルは除く
#  - プラグインは種別単位で除外したうえで、必要なものだけINCLUDE_PLUGINSで追加する
#    (Qt 6.11の汎用デプロイではEXCLUDE_PLUGINSが機能しないため)
#  - CONTENT内の変数をinstall時に評価させるため、マクロ版ではなく関数版(qt6_)を使う
if(UNIX AND NOT APPLE AND HAGOROMO_RELEASE_BUILD)
    qt6_generate_deploy_script(
        TARGET Hagoromo
        OUTPUT_SCRIPT hagoromo_deploy_script
        CONTENT [=[
# CMAKE_INSTALL_PREFIXが相対パスの場合(scripts/build.sh)、Qtのデプロイ処理内の
# file(RELATIVE_PATH)が失敗するため絶対パスにしておく
get_filename_component(QT_DEPLOY_PREFIX "${QT_DEPLOY_PREFIX}" ABSOLUTE)
get_filename_component(CMAKE_INSTALL_PREFIX "${CMAKE_INSTALL_PREFIX}" ABSOLUTE)
qt6_deploy_qml_imports(TARGET Hagoromo PLUGINS_FOUND plugins_found)
foreach(style IN ITEMS FluentWinUI3 Fusion Imagine Universal)
    file(REMOVE_RECURSE "${QT_DEPLOY_PREFIX}/${QT_DEPLOY_QML_DIR}/QtQuick/Controls/${style}")
    list(FILTER plugins_found EXCLUDE REGEX "/QtQuick/Controls/${style}/")
endforeach()
qt6_deploy_runtime_dependencies(
    EXECUTABLE "$<TARGET_FILE:Hagoromo>"
    ADDITIONAL_MODULES ${plugins_found}
    GENERATE_QT_CONF
    NO_TRANSLATIONS
    EXCLUDE_PLUGIN_TYPES
        egldeviceintegrations
        generic
        imageformats
        networkinformation
        platforminputcontexts
        qmltooling
        sqldrivers
        vectorimageformats
    INCLUDE_PLUGINS
        qwayland
        qsqlite
        qgif qicns qico qjpeg qsvg qtga qtiff qwbmp qwebp
        composeplatforminputcontextplugin
        ibusplatforminputcontextplugin
)
]=]
    )
    install(SCRIPT ${hagoromo_deploy_script})
endif()

get_target_property(HAGOROMO_ADDITIONAL_LIBRARIES HagoromoLib HAGOROMO_ADDITIONAL_LIBRARIES)
if(WIN32)
    set(post_copy_destination_dir "$<TARGET_FILE_DIR:Hagoromo>")
elseif(APPLE)
    set(post_copy_destination_dir "$<TARGET_FILE_DIR:Hagoromo>/../Frameworks/")
else()
    set(post_copy_destination_dir "$<TARGET_FILE_DIR:Hagoromo>")
endif()
foreach(library_path IN LISTS HAGOROMO_ADDITIONAL_LIBRARIES)
    message(STATUS "  path=${library_path}")
    add_custom_command(TARGET Hagoromo POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory
            "${post_copy_destination_dir}"
    )
    add_custom_command(TARGET Hagoromo POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${library_path}"
            "${post_copy_destination_dir}"
            COMMENT "POST BUILD: copy ${library_path}"
    )
endforeach()
