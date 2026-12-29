cmake_minimum_required(VERSION 3.19)

project(HagoromoLib LANGUAGES CXX C)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(OPENSSL_ROOT_DIR "${CMAKE_SOURCE_DIR}/openssl")
set(ZLIB_ROOT "../zlib")

find_package(Qt6 REQUIRED COMPONENTS
    Core
    Gui
    Network
    LinguistTools
)
find_package(Qt6 OPTIONAL_COMPONENTS
    Core5Compat
    HttpServer
    Sql
    Xml
    WebSockets
)
find_package(OpenSSL REQUIRED)
find_package(ZLIB REQUIRED)
qt_standard_project_setup(
    I18N_TRANSLATED_LANGUAGES ja
)

add_library(HagoromoLib STATIC
    account/accountmanager.cpp
    account/accountmanager.h
    account/authorization.cpp
    account/authorization.h
    account/dpopsessionstore.cpp
    account/dpopsessionstore.h
    account/identityresolver.cpp
    account/identityresolver.h
    account/serviceendpointresolver.cpp
    account/serviceendpointresolver.h
    account/sessionstatestore.cpp
    account/sessionstatestore.h
    atprotocol/accessatprotocol.cpp
    atprotocol/accessatprotocol.h
    atprotocol/app/bsky/actor/appbskyactorgetpreferences.cpp
    atprotocol/app/bsky/actor/appbskyactorgetpreferences.h
    atprotocol/app/bsky/actor/appbskyactorgetprofile.cpp
    atprotocol/app/bsky/actor/appbskyactorgetprofile.h
    atprotocol/app/bsky/actor/appbskyactorgetprofiles.cpp
    atprotocol/app/bsky/actor/appbskyactorgetprofiles.h
    atprotocol/app/bsky/actor/appbskyactorputpreferences.cpp
    atprotocol/app/bsky/actor/appbskyactorputpreferences.h
    atprotocol/app/bsky/actor/appbskyactorsearchactors.cpp
    atprotocol/app/bsky/actor/appbskyactorsearchactors.h
    atprotocol/app/bsky/actor/appbskyactorsearchactorstypeahead.cpp
    atprotocol/app/bsky/actor/appbskyactorsearchactorstypeahead.h
    atprotocol/app/bsky/bookmark/appbskybookmarkcreatebookmark.cpp
    atprotocol/app/bsky/bookmark/appbskybookmarkcreatebookmark.h
    atprotocol/app/bsky/bookmark/appbskybookmarkdeletebookmark.cpp
    atprotocol/app/bsky/bookmark/appbskybookmarkdeletebookmark.h
    atprotocol/app/bsky/bookmark/appbskybookmarkgetbookmarks.cpp
    atprotocol/app/bsky/bookmark/appbskybookmarkgetbookmarks.h
    atprotocol/app/bsky/draft/appbskydraftcreatedraft.cpp
    atprotocol/app/bsky/draft/appbskydraftcreatedraft.h
    atprotocol/app/bsky/draft/appbskydraftdeletedraft.cpp
    atprotocol/app/bsky/draft/appbskydraftdeletedraft.h
    atprotocol/app/bsky/draft/appbskydraftgetdrafts.cpp
    atprotocol/app/bsky/draft/appbskydraftgetdrafts.h
    atprotocol/app/bsky/draft/appbskydraftupdatedraft.cpp
    atprotocol/app/bsky/draft/appbskydraftupdatedraft.h
    atprotocol/app/bsky/feed/appbskyfeedgetactorfeeds.cpp
    atprotocol/app/bsky/feed/appbskyfeedgetactorfeeds.h
    atprotocol/app/bsky/feed/appbskyfeedgetactorlikes.cpp
    atprotocol/app/bsky/feed/appbskyfeedgetactorlikes.h
    atprotocol/app/bsky/feed/appbskyfeedgetauthorfeed.cpp
    atprotocol/app/bsky/feed/appbskyfeedgetauthorfeed.h
    atprotocol/app/bsky/feed/appbskyfeedgetfeed.cpp
    atprotocol/app/bsky/feed/appbskyfeedgetfeed.h
    atprotocol/app/bsky/feed/appbskyfeedgetfeedgenerator.cpp
    atprotocol/app/bsky/feed/appbskyfeedgetfeedgenerator.h
    atprotocol/app/bsky/feed/appbskyfeedgetfeedgenerators.cpp
    atprotocol/app/bsky/feed/appbskyfeedgetfeedgenerators.h
    atprotocol/app/bsky/feed/appbskyfeedgetlikes.cpp
    atprotocol/app/bsky/feed/appbskyfeedgetlikes.h
    atprotocol/app/bsky/feed/appbskyfeedgetlistfeed.cpp
    atprotocol/app/bsky/feed/appbskyfeedgetlistfeed.h
    atprotocol/app/bsky/feed/appbskyfeedgetposts.cpp
    atprotocol/app/bsky/feed/appbskyfeedgetposts.h
    atprotocol/app/bsky/feed/appbskyfeedgetpostthread.cpp
    atprotocol/app/bsky/feed/appbskyfeedgetpostthread.h
    atprotocol/app/bsky/feed/appbskyfeedgetpostversions.cpp
    atprotocol/app/bsky/feed/appbskyfeedgetpostversions.h
    atprotocol/app/bsky/feed/appbskyfeedgetquotes.cpp
    atprotocol/app/bsky/feed/appbskyfeedgetquotes.h
    atprotocol/app/bsky/feed/appbskyfeedgetrepostedby.cpp
    atprotocol/app/bsky/feed/appbskyfeedgetrepostedby.h
    atprotocol/app/bsky/feed/appbskyfeedgettimeline.cpp
    atprotocol/app/bsky/feed/appbskyfeedgettimeline.h
    atprotocol/app/bsky/feed/appbskyfeedsearchposts.cpp
    atprotocol/app/bsky/feed/appbskyfeedsearchposts.h
    atprotocol/app/bsky/feed/appbskyfeedsearchpostsv2.cpp
    atprotocol/app/bsky/feed/appbskyfeedsearchpostsv2.h
    atprotocol/app/bsky/graph/appbskygraphgetactorstarterpacks.cpp
    atprotocol/app/bsky/graph/appbskygraphgetactorstarterpacks.h
    atprotocol/app/bsky/graph/appbskygraphgetblocks.cpp
    atprotocol/app/bsky/graph/appbskygraphgetblocks.h
    atprotocol/app/bsky/graph/appbskygraphgetfollowers.cpp
    atprotocol/app/bsky/graph/appbskygraphgetfollowers.h
    atprotocol/app/bsky/graph/appbskygraphgetfollows.cpp
    atprotocol/app/bsky/graph/appbskygraphgetfollows.h
    atprotocol/app/bsky/graph/appbskygraphgetknownfollowers.cpp
    atprotocol/app/bsky/graph/appbskygraphgetknownfollowers.h
    atprotocol/app/bsky/graph/appbskygraphgetlist.cpp
    atprotocol/app/bsky/graph/appbskygraphgetlist.h
    atprotocol/app/bsky/graph/appbskygraphgetlistblocks.cpp
    atprotocol/app/bsky/graph/appbskygraphgetlistblocks.h
    atprotocol/app/bsky/graph/appbskygraphgetlistmutes.cpp
    atprotocol/app/bsky/graph/appbskygraphgetlistmutes.h
    atprotocol/app/bsky/graph/appbskygraphgetlists.cpp
    atprotocol/app/bsky/graph/appbskygraphgetlists.h
    atprotocol/app/bsky/graph/appbskygraphgetmutes.cpp
    atprotocol/app/bsky/graph/appbskygraphgetmutes.h
    atprotocol/app/bsky/graph/appbskygraphgetstarterpack.cpp
    atprotocol/app/bsky/graph/appbskygraphgetstarterpack.h
    atprotocol/app/bsky/graph/appbskygraphgetstarterpacks.cpp
    atprotocol/app/bsky/graph/appbskygraphgetstarterpacks.h
    atprotocol/app/bsky/graph/appbskygraphmuteactor.cpp
    atprotocol/app/bsky/graph/appbskygraphmuteactor.h
    atprotocol/app/bsky/graph/appbskygraphmuteactorlist.cpp
    atprotocol/app/bsky/graph/appbskygraphmuteactorlist.h
    atprotocol/app/bsky/graph/appbskygraphmutethread.cpp
    atprotocol/app/bsky/graph/appbskygraphmutethread.h
    atprotocol/app/bsky/graph/appbskygraphunmuteactor.cpp
    atprotocol/app/bsky/graph/appbskygraphunmuteactor.h
    atprotocol/app/bsky/graph/appbskygraphunmuteactorlist.cpp
    atprotocol/app/bsky/graph/appbskygraphunmuteactorlist.h
    atprotocol/app/bsky/graph/appbskygraphunmutethread.cpp
    atprotocol/app/bsky/graph/appbskygraphunmutethread.h
    atprotocol/app/bsky/labeler/appbskylabelergetservices.cpp
    atprotocol/app/bsky/labeler/appbskylabelergetservices.h
    atprotocol/app/bsky/notification/appbskynotificationgetpreferences.cpp
    atprotocol/app/bsky/notification/appbskynotificationgetpreferences.h
    atprotocol/app/bsky/notification/appbskynotificationlistnotifications.cpp
    atprotocol/app/bsky/notification/appbskynotificationlistnotifications.h
    atprotocol/app/bsky/notification/appbskynotificationputactivitysubscription.cpp
    atprotocol/app/bsky/notification/appbskynotificationputactivitysubscription.h
    atprotocol/app/bsky/notification/appbskynotificationputpreferences.cpp
    atprotocol/app/bsky/notification/appbskynotificationputpreferences.h
    atprotocol/app/bsky/notification/appbskynotificationputpreferencesv2.cpp
    atprotocol/app/bsky/notification/appbskynotificationputpreferencesv2.h
    atprotocol/app/bsky/notification/appbskynotificationupdateseen.cpp
    atprotocol/app/bsky/notification/appbskynotificationupdateseen.h
    atprotocol/app/bsky/unspecced/appbskyunspeccedgetconfig.cpp
    atprotocol/app/bsky/unspecced/appbskyunspeccedgetconfig.h
    atprotocol/app/bsky/unspecced/appbskyunspeccedgetpopularfeedgenerators.cpp
    atprotocol/app/bsky/unspecced/appbskyunspeccedgetpopularfeedgenerators.h
    atprotocol/app/bsky/unspecced/appbskyunspeccedgetpostthreadv2.cpp
    atprotocol/app/bsky/unspecced/appbskyunspeccedgetpostthreadv2.h
    atprotocol/app/bsky/video/appbskyvideogetjobstatus.cpp
    atprotocol/app/bsky/video/appbskyvideogetjobstatus.h
    atprotocol/app/bsky/video/appbskyvideogetuploadlimits.cpp
    atprotocol/app/bsky/video/appbskyvideogetuploadlimits.h
    atprotocol/app/bsky/video/appbskyvideouploadvideo.cpp
    atprotocol/app/bsky/video/appbskyvideouploadvideo.h
    atprotocol/app/chronosky/plan/appchronoskyplangetusage.cpp
    atprotocol/app/chronosky/plan/appchronoskyplangetusage.h
    atprotocol/app/chronosky/schedule/appchronoskyscheduledeletepost.cpp
    atprotocol/app/chronosky/schedule/appchronoskyscheduledeletepost.h
    atprotocol/app/chronosky/schedule/appchronoskyschedulegetpost.cpp
    atprotocol/app/chronosky/schedule/appchronoskyschedulegetpost.h
    atprotocol/app/chronosky/schedule/appchronoskyschedulelistitems.cpp
    atprotocol/app/chronosky/schedule/appchronoskyschedulelistitems.h
    atprotocol/chat/bsky/actor/chatbskyactordeleteaccount.cpp
    atprotocol/chat/bsky/actor/chatbskyactordeleteaccount.h
    atprotocol/chat/bsky/actor/chatbskyactorexportaccountdata.cpp
    atprotocol/chat/bsky/actor/chatbskyactorexportaccountdata.h
    atprotocol/chat/bsky/convo/chatbskyconvoacceptconvo.cpp
    atprotocol/chat/bsky/convo/chatbskyconvoacceptconvo.h
    atprotocol/chat/bsky/convo/chatbskyconvoaddreaction.cpp
    atprotocol/chat/bsky/convo/chatbskyconvoaddreaction.h
    atprotocol/chat/bsky/convo/chatbskyconvodeletemessageforself.cpp
    atprotocol/chat/bsky/convo/chatbskyconvodeletemessageforself.h
    atprotocol/chat/bsky/convo/chatbskyconvogetconvo.cpp
    atprotocol/chat/bsky/convo/chatbskyconvogetconvo.h
    atprotocol/chat/bsky/convo/chatbskyconvogetconvoavailability.cpp
    atprotocol/chat/bsky/convo/chatbskyconvogetconvoavailability.h
    atprotocol/chat/bsky/convo/chatbskyconvogetconvoformembers.cpp
    atprotocol/chat/bsky/convo/chatbskyconvogetconvoformembers.h
    atprotocol/chat/bsky/convo/chatbskyconvogetlog.cpp
    atprotocol/chat/bsky/convo/chatbskyconvogetlog.h
    atprotocol/chat/bsky/convo/chatbskyconvogetmessages.cpp
    atprotocol/chat/bsky/convo/chatbskyconvogetmessages.h
    atprotocol/chat/bsky/convo/chatbskyconvoleaveconvo.cpp
    atprotocol/chat/bsky/convo/chatbskyconvoleaveconvo.h
    atprotocol/chat/bsky/convo/chatbskyconvolistconvos.cpp
    atprotocol/chat/bsky/convo/chatbskyconvolistconvos.h
    atprotocol/chat/bsky/convo/chatbskyconvomuteconvo.cpp
    atprotocol/chat/bsky/convo/chatbskyconvomuteconvo.h
    atprotocol/chat/bsky/convo/chatbskyconvoremovereaction.cpp
    atprotocol/chat/bsky/convo/chatbskyconvoremovereaction.h
    atprotocol/chat/bsky/convo/chatbskyconvosendmessage.cpp
    atprotocol/chat/bsky/convo/chatbskyconvosendmessage.h
    atprotocol/chat/bsky/convo/chatbskyconvosendmessagebatch.cpp
    atprotocol/chat/bsky/convo/chatbskyconvosendmessagebatch.h
    atprotocol/chat/bsky/convo/chatbskyconvounmuteconvo.cpp
    atprotocol/chat/bsky/convo/chatbskyconvounmuteconvo.h
    atprotocol/chat/bsky/convo/chatbskyconvoupdateallread.cpp
    atprotocol/chat/bsky/convo/chatbskyconvoupdateallread.h
    atprotocol/chat/bsky/convo/chatbskyconvoupdateread.cpp
    atprotocol/chat/bsky/convo/chatbskyconvoupdateread.h
    atprotocol/chat/bsky/moderation/chatbskymoderationgetactormetadata.cpp
    atprotocol/chat/bsky/moderation/chatbskymoderationgetactormetadata.h
    atprotocol/chat/bsky/moderation/chatbskymoderationgetmessagecontext.cpp
    atprotocol/chat/bsky/moderation/chatbskymoderationgetmessagecontext.h
    atprotocol/chat/bsky/moderation/chatbskymoderationupdateactoraccess.cpp
    atprotocol/chat/bsky/moderation/chatbskymoderationupdateactoraccess.h
    atprotocol/com/atproto/moderation/comatprotomoderationcreatereport.cpp
    atprotocol/com/atproto/moderation/comatprotomoderationcreatereport.h
    atprotocol/com/atproto/repo/comatprotorepoapplywrites.cpp
    atprotocol/com/atproto/repo/comatprotorepoapplywrites.h
    atprotocol/com/atproto/repo/comatprotorepocreaterecord.cpp
    atprotocol/com/atproto/repo/comatprotorepocreaterecord.h
    atprotocol/com/atproto/repo/comatprotorepodeleterecord.cpp
    atprotocol/com/atproto/repo/comatprotorepodeleterecord.h
    atprotocol/com/atproto/repo/comatprotorepodescriberepo.cpp
    atprotocol/com/atproto/repo/comatprotorepodescriberepo.h
    atprotocol/com/atproto/repo/comatprotorepogetrecord.cpp
    atprotocol/com/atproto/repo/comatprotorepogetrecord.h
    atprotocol/com/atproto/repo/comatprotorepolistrecords.cpp
    atprotocol/com/atproto/repo/comatprotorepolistrecords.h
    atprotocol/com/atproto/repo/comatprotorepoputrecord.cpp
    atprotocol/com/atproto/repo/comatprotorepoputrecord.h
    atprotocol/com/atproto/repo/comatprotorepouploadblob.cpp
    atprotocol/com/atproto/repo/comatprotorepouploadblob.h
    atprotocol/com/atproto/server/comatprotoservercreatesession.cpp
    atprotocol/com/atproto/server/comatprotoservercreatesession.h
    atprotocol/com/atproto/server/comatprotoserverrefreshsession.cpp
    atprotocol/com/atproto/server/comatprotoserverrefreshsession.h
    atprotocol/com/atproto/sync/comatprotosyncgetblob.cpp
    atprotocol/com/atproto/sync/comatprotosyncgetblob.h
    atprotocol/com/atproto/sync/comatprotosyncgetrepo.cpp
    atprotocol/com/atproto/sync/comatprotosyncgetrepo.h
    atprotocol/tech/tokimeki/poll/techtokimekipollgetpoll.cpp
    atprotocol/tech/tokimeki/poll/techtokimekipollgetpoll.h
    atprotocol/lexicons.h
    atprotocol/lexicons_func.cpp
    atprotocol/lexicons_func.h
    atprotocol/lexicons_func_unknown.cpp
    atprotocol/lexicons_func_unknown.h
    cache/listitemscache.cpp
    cache/listitemscache.h
    cache/pinnedpostcache.cpp
    cache/pinnedpostcache.h
    common.h
    content/imagecompressor.cpp
    content/imagecompressor.h
    content/mochottlongpost.cpp
    content/mochottlongpost.h
    content/opengraphprotocol.cpp
    content/opengraphprotocol.h
    content/postedit.cpp
    content/postedit.h
    content/supportprovider.cpp
    content/supportprovider.h
    crypto/encryption.cpp
    crypto/encryption.h
    crypto/encryption_seed.h
    crypto/es256.cpp
    crypto/es256.h
    crypto/jsonwebtoken.cpp
    crypto/jsonwebtoken.h
    encoding/base32.cpp
    encoding/base32.h
    encoding/cardecoder.cpp
    encoding/cardecoder.h
    encoding/leb128.cpp
    encoding/leb128.h
    encoding/tid.cpp
    encoding/tid.h
    extension/app/bsky/actor/appbskyactorputpreferencesex.cpp
    extension/app/bsky/actor/appbskyactorputpreferencesex.h
    extension/app/chronosky/appchronoskymediauploadblob.cpp
    extension/app/chronosky/appchronoskymediauploadblob.h
    extension/app/chronosky/appchronoskyschedulecreatepost.cpp
    extension/app/chronosky/appchronoskyschedulecreatepost.h
    extension/app/chronosky/appchronoskyscheduleupdatepost.cpp
    extension/app/chronosky/appchronoskyscheduleupdatepost.h
    extension/com/atproto/moderation/comatprotomoderationcreatereportex.cpp
    extension/com/atproto/moderation/comatprotomoderationcreatereportex.h
    extension/com/atproto/repo/comatprotorepoapplywritesex.cpp
    extension/com/atproto/repo/comatprotorepoapplywritesex.h
    extension/com/atproto/repo/comatprotorepocreaterecordex.cpp
    extension/com/atproto/repo/comatprotorepocreaterecordex.h
    extension/com/atproto/repo/comatprotorepodeleterecordex.cpp
    extension/com/atproto/repo/comatprotorepodeleterecordex.h
    extension/com/atproto/repo/comatprotorepogetrecordex.cpp
    extension/com/atproto/repo/comatprotorepogetrecordex.h
    extension/com/atproto/repo/comatprotorepolistrecordsex.cpp
    extension/com/atproto/repo/comatprotorepolistrecordsex.h
    extension/com/atproto/repo/comatprotorepoputrecordex.cpp
    extension/com/atproto/repo/comatprotorepoputrecordex.h
    extension/com/atproto/server/comatprotoservercreatesessionex.cpp
    extension/com/atproto/server/comatprotoservercreatesessionex.h
    extension/com/atproto/server/comatprotoserverrefreshsessionex.cpp
    extension/com/atproto/server/comatprotoserverrefreshsessionex.h
    extension/com/atproto/sync/comatprotosyncsubscribereposex.cpp
    extension/com/atproto/sync/comatprotosyncsubscribereposex.h
    extension/directory/plc/directoryplc.cpp
    extension/directory/plc/directoryplc.h
    extension/directory/plc/directoryplclogaudit.cpp
    extension/directory/plc/directoryplclogaudit.h
    extension/com/atproto/identity/comatprotoidentityresolvehandle.cpp
    extension/com/atproto/identity/comatprotoidentityresolvehandle.h
    extension/oauth/oauthpushedauthorizationrequest.cpp
    extension/oauth/oauthpushedauthorizationrequest.h
    extension/oauth/oauthrequesttoken.cpp
    extension/oauth/oauthrequesttoken.h
    extension/oauth/oauthrevoketoken.cpp
    extension/oauth/oauthrevoketoken.h
    extension/site/mochott/sitemochottaccountgetauthorization.cpp
    extension/site/mochott/sitemochottaccountgetauthorization.h
    extension/site/mochott/sitemochottarticlegetarticle.cpp
    extension/site/mochott/sitemochottarticlegetarticle.h
    extension/site/mochott/sitemochottpublicationgetpublication.cpp
    extension/site/mochott/sitemochottpublicationgetpublication.h
    extension/site/standard/sitestandardutil.cpp
    extension/site/standard/sitestandardutil.h
    extension/well-known/wellknownatprotodid.cpp
    extension/well-known/wellknownatprotodid.h
    extension/well-known/wellknownoauthauthorizationserver.cpp
    extension/well-known/wellknownoauthauthorizationserver.h
    extension/well-known/wellknownoauthprotectedresource.cpp
    extension/well-known/wellknownoauthprotectedresource.h
    http/httpaccess.cpp
    http/httpaccess.h
    http/httpaccessmanager.cpp
    http/httpaccessmanager.h
    http/httpreply.cpp
    http/httpreply.h
    http/simplehttpserver.cpp
    http/simplehttpserver.h
    log/logaccess.cpp
    log/logaccess.h
    log/logmanager.cpp
    log/logmanager.h
    moderation/configurablelabels.cpp
    moderation/configurablelabels.h
    moderation/labelerprovider.cpp
    moderation/labelerprovider.h
    moderation/labelprovider.cpp
    moderation/labelprovider.h
    realtime/abstractpostselector.cpp
    realtime/abstractpostselector.h
    realtime/andpostselector.cpp
    realtime/andpostselector.h
    realtime/chatlogsubscriber.cpp
    realtime/chatlogsubscriber.h
    realtime/firehosereceiver.cpp
    realtime/firehosereceiver.h
    realtime/firehoseworker.cpp
    realtime/firehoseworker.h
    realtime/followerspostselector.cpp
    realtime/followerspostselector.h
    realtime/followingpostselector.cpp
    realtime/followingpostselector.h
    realtime/listpostsselector.cpp
    realtime/listpostsselector.h
    realtime/mepostselector.cpp
    realtime/mepostselector.h
    realtime/notpostselector.cpp
    realtime/notpostselector.h
    realtime/orpostselector.cpp
    realtime/orpostselector.h
    realtime/xorpostselector.cpp
    realtime/xorpostselector.h
    standardsite/abstractdocumentsource.cpp
    standardsite/abstractdocumentsource.h
    standardsite/authordocumentsource.cpp
    standardsite/authordocumentsource.h
    standardsite/documentstreamsource.cpp
    standardsite/documentstreamsource.h
    standardsite/publicationresolver.cpp
    standardsite/publicationresolver.h
    standardsite/singledocumentsource.cpp
    standardsite/singledocumentsource.h
    standardsite/standarddocumentitem.h
    standardsite/subscriptiondocumentsource.cpp
    standardsite/subscriptiondocumentsource.h
    util/deviceinfo.cpp
    util/deviceinfo.h
    util/qstringex.h
    # resources
    lib.qrc
)

target_include_directories(HagoromoLib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_include_directories(HagoromoLib PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../3rdparty/cpp-httplib
    ${OPENSSL_INCLUDE_DIR}
)
target_link_libraries(HagoromoLib PRIVATE
    Qt6::Core
    $<$<TARGET_EXISTS:Qt6::Core5Compat>:Qt6::Core5Compat>
    Qt6::Gui
    $<$<TARGET_EXISTS:Qt6::HttpServer>:Qt6::HttpServer>
    Qt6::Network
    $<$<TARGET_EXISTS:Qt6::Sql>:Qt6::Sql>
    $<$<TARGET_EXISTS:Qt6::Xml>:Qt6::Xml>
    $<$<TARGET_EXISTS:Qt6::WebSockets>:Qt6::WebSockets>
    OpenSSL::SSL
    OpenSSL::Crypto
    ZLIB::ZLIB
)

target_compile_definitions(HagoromoLib PRIVATE
    HAGOROMOLIB_LIBRARY
    CPPHTTPLIB_ZLIB_SUPPORT # zlib support for cpp-httplib
    QT_NO_CONTEXTLESS_CONNECT
)

qt_add_translations(HagoromoLib)

set(HAGOROMO_ADDITIONAL_LIBRARIES)
if (ZLIB_FOUND)
    target_include_directories(HagoromoLib PRIVATE ${ZLIB_INCLUDE_DIRS})
    target_link_libraries(HagoromoLib PRIVATE ${ZLIB_LIBRARIES})

    get_filename_component(ZLIB_ROOT_ABS ${ZLIB_ROOT} ABSOLUTE)
    if(WIN32)
        if(CMAKE_BUILD_TYPE STREQUAL "Debug")
            set(ZLIB_DLL_PATH "${ZLIB_ROOT_ABS}/bin/zlibd.dll")
        else()
            set(ZLIB_DLL_PATH "${ZLIB_ROOT_ABS}/bin/zlib.dll")
        endif()
    elseif(APPLE)
        set(ZLIB_DLL_PATH "${ZLIB_ROOT_ABS}/lib/libz.1.dylib")
    else()
        # set(ZLIB_DLL_PATH "${ZLIB_ROOT_ABS}/lib/libz.so")
    endif()
    if (EXISTS "${ZLIB_DLL_PATH}")
        message(STATUS  "ZLIB_FOUND=${ZLIB_FOUND} ZLIB_DLL_PATH=${ZLIB_DLL_PATH}")
        if(WIN32)
            install(FILES "${ZLIB_DLL_PATH}"
                DESTINATION ${CMAKE_INSTALL_LIBDIR}
            )
        endif()
        list(APPEND HAGOROMO_ADDITIONAL_LIBRARIES ${ZLIB_DLL_PATH})
    endif()
endif()

if(OPENSSL_FOUND)
    if (EXISTS "${OPENSSL_CRYPTO_LIBRARY}")
        message(STATUS "OPENSSL_CRYPTO_LIBRARY=${OPENSSL_CRYPTO_LIBRARY}")
        list(APPEND HAGOROMO_ADDITIONAL_LIBRARIES ${OPENSSL_CRYPTO_LIBRARY})
    endif()
    if (EXISTS "${OPENSSL_SSL_LIBRARY}")
        message(STATUS "OPENSSL_SSL_LIBRARY=${OPENSSL_SSL_LIBRARY}")
        list(APPEND HAGOROMO_ADDITIONAL_LIBRARIES ${OPENSSL_SSL_LIBRARY})
    endif()
endif()
# 実行時に必要になるライブラリファイルを保存しておく
set_target_properties(HagoromoLib PROPERTIES HAGOROMO_ADDITIONAL_LIBRARIES "${HAGOROMO_ADDITIONAL_LIBRARIES}")
