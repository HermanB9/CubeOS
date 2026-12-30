// Included by network.cpp inside cube's private network namespace.
// MQTT is a subscriber only. Cloud reports never carry LAN command tickets.
struct CloudChannel {
    char topic[48]{};
    uint8_t key[32]{};
    uint64_t last=0;
};
static struct {
    char host[128]{},user[97]{},password[193]{},filter[48]{};
    int port=0;
    CloudChannel channels[4];
    esp_mqtt_client_handle_t client=nullptr;
} cloud;

static bool parseCloud(cJSON *j){
    auto text=[&](const char *name){return cJSON_GetStringValue(get(j,name));};
    auto host=text("host"),user=text("user"),pass=text("password"),group=text("group");
    int port=value(j,"port",65535);
    if(!host||!*host||strlen(host)>=sizeof(cloud.host)||port<1||
       !user||!*user||strlen(user)>=sizeof(cloud.user)||
       !pass||!*pass||strlen(pass)>=sizeof(cloud.password)||
       !group||strlen(group)!=24||strspn(group,"0123456789abcdef")!=24)return false;
    auto keys=get(j,"keys");
    const char *ids[]={"pc","gpu1","gpu2","gpu3"};
    int mask=0;
    for(int i=0;i<4;i++){
        auto entry=get(keys,ids[i]);
        if(!entry)continue;
        auto key=cJSON_GetStringValue(entry);
        if(!key||strlen(key)!=64||strspn(key,"0123456789abcdef")!=64)return false;
        auto &ch=cloud.channels[i];
        snprintf(ch.topic,sizeof(ch.topic),"cubeos/%s/%s",group,ids[i]);
        for(int k=0;k<32;k++){
            char hex[]={key[2*k],key[2*k+1],0};
            ch.key[k]=strtoul(hex,nullptr,16);
        }
        mask|=2<<i;
    }
    if(!mask)return false;
    strcopy(cloud.host,host);strcopy(cloud.user,user);strcopy(cloud.password,pass);
    snprintf(cloud.filter,sizeof(cloud.filter),"cubeos/%s/+",group);
    cloud.port=port;
    sources.fetch_or(mask);
    return true;
}

static void readCloud(){
    storage_service_lease_t lease{};
    if(storage_service_acquire(&lease)!=ESP_OK)return;
    char raw[2049]{};
    size_t n=0;
    auto *file=fopen("/sdcard/CubeOS/cloud.json","rb");
    if(file){
        n=fread(raw,1,sizeof(raw),file);
        fclose(file);
    }
    storage_service_release(&lease);
    if(!file)return;
    auto *j=n<sizeof(raw)?cJSON_ParseWithOpts(raw,nullptr,true):nullptr;
    if(!j||!parseCloud(j))cloudState=6;
    cJSON_Delete(j);
}

// Wire format: big-endian UTC seconds, compact JSON, HMAC-SHA256(topic || NUL || seconds || JSON).
static bool authentic(const CloudChannel &ch,const uint8_t *input,size_t size,const uint8_t *tag){
    psa_key_attributes_t attrs=PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_type(&attrs,PSA_KEY_TYPE_HMAC);
    psa_set_key_usage_flags(&attrs,PSA_KEY_USAGE_VERIFY_MESSAGE);
    psa_set_key_algorithm(&attrs,PSA_ALG_HMAC(PSA_ALG_SHA_256));
    psa_key_id_t id{};
    if(psa_crypto_init()!=PSA_SUCCESS||psa_import_key(&attrs,ch.key,32,&id)!=PSA_SUCCESS)return false;
    bool ok=psa_mac_verify(id,PSA_ALG_HMAC(PSA_ALG_SHA_256),input,size,tag,32)==PSA_SUCCESS;
    psa_destroy_key(id);
    return ok;
}

static void cloudData(const esp_mqtt_event_t &e){
    if(!paired||!e.topic||!e.data||e.retain||e.current_data_offset||e.data_len!=e.total_data_len||
       e.data_len<42||e.data_len>768)return;
    for(int i=0;i<4;i++){
        auto &ch=cloud.channels[i];
        if(!ch.topic[0]||int(strlen(ch.topic))!=e.topic_len||memcmp(e.topic,ch.topic,e.topic_len))continue;
        auto data=reinterpret_cast<const uint8_t*>(e.data);
        char sample[769];
        uint64_t stamp=0;
        auto verify=[&](const uint8_t *bytes,size_t size,const uint8_t *tag){
            return authentic(ch,bytes,size,tag);
        };
        auto result=readFrame(ch.topic,data,e.data_len,e.retain,time(nullptr),ch.last,verify,sample,stamp);
        if(result==FrameResult::Ignore)return;
        if(result==FrameResult::Invalid){cloudState=5;return;}
        auto *j=cJSON_ParseWithOpts(sample,nullptr,true);
        if(!j)return;
        Report r=decode(j);
        bool valid=value(j,"state",6)>=0;
        cJSON_Delete(j);
        if(!valid||!paired)return;
        ch.last=stamp;
        xSemaphoreTake(guard,portMAX_DELAY);
        r.seq=reports[i+1].seq+1;
        reports[i+1]=r;
        received[i+1]=esp_timer_get_time();
        xSemaphoreGive(guard);
        cloudState=2;
        return;
    }
}

static void cloudEvent(void*,esp_event_base_t,int32_t,void *arg){
    auto &e=*static_cast<esp_mqtt_event_t*>(arg);
    switch(e.event_id){
    case MQTT_EVENT_CONNECTED:
        cloudState=esp_mqtt_client_subscribe_single(e.client,cloud.filter,1)<0?4:1;
        break;
    case MQTT_EVENT_SUBSCRIBED:
        cloudState=e.data_len>0&&e.data&&uint8_t(e.data[0])>=128?4:2;
        break;
    case MQTT_EVENT_ERROR:
    case MQTT_EVENT_DISCONNECTED:cloudState=3;break;
    case MQTT_EVENT_DATA:cloudData(e);break;
    default:break;
    }
}

// Lifecycle belongs to the background network worker, never the display task.
static void manageCloud(){
    if(!cloud.port)return;
    if(!paired||!online||time(nullptr)<1700000000){
        if(cloud.client){
            esp_mqtt_client_destroy(cloud.client);
            cloud.client=nullptr;
        }
        cloudState=0;
        return;
    }
    if(cloud.client)return;
    esp_mqtt_client_config_t cfg{};
    cfg.broker.address.hostname=cloud.host;
    cfg.broker.address.port=cloud.port;
    cfg.broker.address.transport=MQTT_TRANSPORT_OVER_SSL;
    cfg.broker.verification.crt_bundle_attach=esp_crt_bundle_attach;
    cfg.credentials.username=cloud.user;
    cfg.credentials.authentication.password=cloud.password;
    cfg.session.protocol_ver=MQTT_PROTOCOL_V_3_1_1;
    cfg.network.reconnect_timeout_ms=10000;
    cfg.task.stack_size=10240;
    cfg.task.priority=3;
    cfg.buffer.size=1536;
    cloudState=1;
    cloud.client=esp_mqtt_client_init(&cfg);
    if(!cloud.client||esp_mqtt_client_register_event(cloud.client,MQTT_EVENT_ANY,cloudEvent,nullptr)!=ESP_OK||
       esp_mqtt_client_start(cloud.client)!=ESP_OK){
        if(cloud.client)esp_mqtt_client_destroy(cloud.client);
        cloud.client=nullptr;
        cloudState=3;
    }
}
