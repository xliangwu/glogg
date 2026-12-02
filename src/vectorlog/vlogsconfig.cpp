#include "vlogsconfig.h"

VLogsConfig::VLogsConfig() :
    baseUrl_( "https://vlogs-api.aispeech.com" ),
    limit_( 5000 ),
    k8sClusters_( "d1-prod,d2-prod,d3-prod" )
{
}

void VLogsConfig::saveToStorage( QSettings& settings ) const
{
    settings.beginGroup( "vlogs" );
    settings.setValue( "username", username_ );
    settings.setValue( "password", password_ );
    settings.setValue( "baseUrl", baseUrl_ );
    settings.setValue( "limit", limit_ );
    settings.setValue( "k8sClusters", k8sClusters_ );
    settings.endGroup();

    settings.beginGroup( "vlogs/services" );
    settings.setValue( "size", services_.size() );
    for ( int i = 0; i < services_.size(); ++i ) {
        const VLogsService& s = services_.at( i );
        settings.setValue( QString( "%1/name" ).arg( i + 1 ), s.name );
        settings.setValue( QString( "%1/logType" ).arg( i + 1 ), s.logType );
        settings.setValue( QString( "%1/appName" ).arg( i + 1 ), s.appName );
        settings.setValue( QString( "%1/podProject" ).arg( i + 1 ), s.podProject );
        settings.setValue( QString( "%1/fields" ).arg( i + 1 ), s.fields );
    }
    settings.endGroup();
}

void VLogsConfig::retrieveFromStorage( QSettings& settings )
{
    settings.beginGroup( "vlogs" );
    username_ = settings.value( "username" ).toString();
    password_ = settings.value( "password" ).toString();
    baseUrl_ = settings.value( "baseUrl", "https://vlogs-api.aispeech.com" ).toString();
    limit_ = settings.value( "limit", 5000 ).toInt();
    k8sClusters_ = settings.value( "k8sClusters", "d1-prod,d2-prod,d3-prod" ).toString();
    settings.endGroup();

    services_.clear();
    settings.beginGroup( "vlogs/services" );
    int size = settings.value( "size", 0 ).toInt();
    for ( int i = 0; i < size; ++i ) {
        VLogsService s;
        s.name = settings.value( QString( "%1/name" ).arg( i + 1 ) ).toString();
        s.logType = settings.value( QString( "%1/logType" ).arg( i + 1 ) ).toString();
        s.appName = settings.value( QString( "%1/appName" ).arg( i + 1 ) ).toString();
        s.podProject = settings.value( QString( "%1/podProject" ).arg( i + 1 ) ).toString();
        s.fields = settings.value( QString( "%1/fields" ).arg( i + 1 ) ).toString();
        services_.append( s );
    }
    settings.endGroup();
}
