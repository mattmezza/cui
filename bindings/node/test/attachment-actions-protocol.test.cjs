'use strict';
const assert=require('node:assert/strict'),{App,attachment,column}=require('..');
const native=require(process.env.CUI_NODE_ADDON);
const app=new App();try{
 const mode=process.env.CUI_ATTACHMENT_FIXTURE;
 const dispatchCategory=1<<8;
 if(mode==='capacity') {
  app.mount(column().children(attachment('file').on_attachment_action(()=>{})));
  assert.throws(()=>app.step(),{message:'capacity'});
 }else if(['valid','index-only','source-only'].includes(mode)) {
  const event=app.poll_component_notification_v1();
  assert.equal(event.action,'retry');assert.equal(event.part,'media-retry');assert.equal(event.source,process.env.CUI_ATTACHMENT_FIXTURE==='index-only'?undefined:'pointer');
  assert.equal(event.eventIndex,process.env.CUI_ATTACHMENT_FIXTURE==='source-only'?undefined:0xffffffff);assert.equal(event.frame,(1n<<64n)-1n);
  assert.deepEqual(event.handle,{slot:0xffffffff,generation:0xfffffffe});
  const raw=native.pollTypedDispatchEvent(app.handle,dispatchCategory);
  assert.deepEqual(app._value_notification_v1(raw),event);
 }else {
  assert.throws(()=>app.poll_component_notification_v1(),/invalid/);
  assert.throws(()=>native.pollTypedDispatchEvent(app.handle,dispatchCategory),/invalid/);
 }
}finally{app.dispose();}
