import { useEffect, useState } from "react";
import { ipc } from "@/lib/electron-ipc";
import { useSerialDevices, type SerialDevice } from "@/lib/hooks/use-serial-devices";
import { Label } from "@/components/ui/label";
import { Button } from "@/components/ui/button";
import { Badge } from "@/components/ui/badge";
import { Card } from "@/components/ui/card";
import {
  Select,
  SelectContent,
  SelectItem,
  SelectTrigger,
  SelectValue,
} from "@/components/ui/select";
import { Save, RefreshCw, Trash2 } from "lucide-react";

type DeviceConfig = {
  id: number;
  device_id: string;
  device_name: string | null;
  device_model: string;
  baud_rate: number;
  features: string | null;
  created_at: string;
  updated_at: string;
};

type DeviceModel = {
  name: string;
  baudRate: number;
  features: string;
  description: string;
};

const DEVICE_MODELS: DeviceModel[] = [
  {
    name: "DHM-15B",
    baudRate: 4800,
    features: "weight,height,blood_pressure",
    description: "เครื่องวัดส่วนสูง น้ำหนัก ความดัน (4800 baud) • วัดได้: น้ำหนัก ส่วนสูง ความดันโลหิต ชีพจร"
  },
  {
    name: "DHM-300",
    baudRate: 4800,
    features: "weight,height",
    description: "เครื่องวัดส่วนสูง น้ำหนัก (4800 baud) • วัดได้: น้ำหนัก ส่วนสูง"
  },
  {
    name: "DHM-100",
    baudRate: 9600,
    features: "weight,height",
    description: "เครื่องวัดส่วนสูง น้ำหนัก (9600 baud) • วัดได้: น้ำหนัก ส่วนสูง"
  }
];

export function DeviceConfigSection() {
  const devices = useSerialDevices();
  const [configs, setConfigs] = useState<DeviceConfig[]>([]);
  const [selectedModels, setSelectedModels] = useState<Record<string, string>>({});
  const [saving, setSaving] = useState<string | null>(null);
  const [deleting, setDeleting] = useState<string | null>(null);

  // Listen for console log events from main process
  useEffect(() => {
    console.log('[DEVICE-CONFIG] Setting up console log listener...');
    
    const unsubscribe = ipc.on<{ message: string; level: string; timestamp: string }>('console:log', (payload) => {
      const style = payload.level === 'error' ? 'color: red; font-weight: bold' 
        : payload.level === 'warn' ? 'color: orange; font-weight: bold' 
        : 'color: blue';
      console.log(`%c${payload.message}`, style);
    });

    console.log('[DEVICE-CONFIG] Console log listener ready');

    return () => {
      console.log('[DEVICE-CONFIG] Removing console log listener');
      unsubscribe();
    };
  }, []);

  const loadConfigs = async () => {
    try {
      const result = await ipc.invoke<DeviceConfig[]>("device:get-all-configs");
      setConfigs(result || []);
      
      // Load selected models from configs
      const models: Record<string, string> = {};
      (result || []).forEach((config) => {
        models[config.device_id] = config.device_model;
      });
      setSelectedModels(models);
    } catch (error) {
      console.error("Failed to load device configs:", error);
    }
  };

  useEffect(() => {
    loadConfigs();
  }, []);

  const handleModelChange = (deviceId: string, modelName: string) => {
    setSelectedModels((prev) => ({
      ...prev,
      [deviceId]: modelName
    }));
  };

  const handleSaveConfig = async (device: SerialDevice) => {
    console.log('[DEVICE-CONFIG] ========================================');
    console.log('[DEVICE-CONFIG] handleSaveConfig CALLED!');
    console.log('[DEVICE-CONFIG] Device:', device);
    
    const modelName = selectedModels[device.deviceId];
    console.log('[DEVICE-CONFIG] Selected Model:', modelName);
    
    if (!modelName) {
      console.log('[DEVICE-CONFIG] ❌ No model selected!');
      alert("กรุณาเลือก Model ของเครื่อง");
      return;
    }

    setSaving(device.deviceId);
    console.log(`[DEVICE-CONFIG] 🚀 เริ่มบันทึกการตั้งค่าสำหรับ Device: ${device.deviceId}`);
    console.log(`[DEVICE-CONFIG] 📋 Model: ${modelName}`);
    
    try {
      const model = DEVICE_MODELS.find((m) => m.name === modelName);
      if (!model) {
        console.log('[DEVICE-CONFIG] ❌ Model not found in DEVICE_MODELS!');
        throw new Error("Model not found");
      }

      console.log(`[DEVICE-CONFIG] 📤 กำลังส่งคำสั่ง...`);
      console.log(`[DEVICE-CONFIG] Device ID: ${device.deviceId}, Model: ${model.name}, Baud Rate: ${model.baudRate}`);
      console.log('[DEVICE-CONFIG] Calling ipc.invoke("device:set-config")...');
      
      const result = await ipc.invoke("device:set-config", {
        deviceId: device.deviceId,
        deviceName: device.deviceName,
        deviceModel: model.name,
        baudRate: model.baudRate,
        features: model.features
      }) as { ok?: boolean; warning?: string; error?: string; message?: string };

      console.log("[DEVICE-CONFIG] 📬 ได้รับผลลัพธ์:", result);
      console.log("[DEVICE-CONFIG] Result type:", typeof result);
      console.log("[DEVICE-CONFIG] Result keys:", Object.keys(result || {}));

      // Reload configs
      await loadConfigs();

      if (result.warning) {
        console.warn("[DEVICE-CONFIG] ⚠️ คำเตือน:", result.warning);
        alert(`⚠️ ${result.warning}`);
      } else if (result.ok) {
        console.log("[DEVICE-CONFIG] ✅ บันทึกและส่งคำสั่งสำเร็จ!");
        alert(`✅ บันทึกการตั้งค่า ${modelName} สำหรับ ${device.deviceName} สำเร็จ`);
      } else {
        console.error("[DEVICE-CONFIG] ❌ ล้มเหลว:", result.error);
        alert(`❌ ส่งข้อมูลไม่สำเร็จ: ${result.error || 'Unknown error'}`);
      }
    } catch (error) {
      console.error("[DEVICE-CONFIG] ❌ เกิดข้อผิดพลาด:", error);
      alert("ไม่สามารถบันทึกการตั้งค่าได้");
    } finally {
      setSaving(null);
    }
  };

  const handleDeleteConfig = async (deviceId: string) => {
    if (!confirm("คุณต้องการลบการตั้งค่าของเครื่องนี้หรือไม่?")) {
      return;
    }

    setDeleting(deviceId);
    try {
      await ipc.invoke("device:delete-config", deviceId);
      await loadConfigs();
      setSelectedModels((prev) => {
        const updated = { ...prev };
        delete updated[deviceId];
        return updated;
      });
    } catch (error) {
      console.error("Failed to delete device config:", error);
      alert("ไม่สามารถลบการตั้งค่าได้");
    } finally {
      setDeleting(null);
    }
  };

  const getDeviceConfig = (deviceId: string) => {
    return configs.find((c) => c.device_id === deviceId);
  };

  return (
    <section className="space-y-4">
      <div className="space-y-1">
        <h2 className="text-sm font-semibold">Device Configuration</h2>
        <p className="text-sm text-muted-foreground">
          กำหนด Model ของเครื่องวัดแต่ละตัว เพื่อให้อ่านค่าได้อย่างถูกต้อง
        </p>
      </div>

      {/* Model Information Card */}
      <Card className="p-4 bg-muted/30 border-muted">
        <div className="space-y-2">
          <h3 className="text-xs font-semibold text-muted-foreground">📋 ข้อมูลเครื่องวัดแต่ละรุ่น</h3>
          <div className="grid gap-2 text-xs">
            <div className="flex items-start gap-2">
              <span className="font-medium min-w-[80px]">DHM-15B:</span>
              <span className="text-muted-foreground">
                น้ำหนัก (Weight) • ส่วนสูง (Height) • ความดันโลหิต (Blood Pressure) • ชีพจร (Pulse)
              </span>
            </div>
            <div className="flex items-start gap-2">
              <span className="font-medium min-w-[80px]">DHM-300:</span>
              <span className="text-muted-foreground">
                น้ำหนัก (Weight) • ส่วนสูง (Height)
              </span>
            </div>
            <div className="flex items-start gap-2">
              <span className="font-medium min-w-[80px]">DHM-100:</span>
              <span className="text-muted-foreground">
                น้ำหนัก (Weight) • ส่วนสูง (Height)
              </span>
            </div>
          </div>
        </div>
      </Card>

      {devices.length === 0 ? (
        <Card className="p-6 text-center text-muted-foreground">
          <p>ไม่พบอุปกรณ์ที่เชื่อมต่อ</p>
          <p className="text-sm mt-2">
            ตรวจสอบว่า Serial Port ถูกต้องและอุปกรณ์ออนไลน์อยู่
          </p>
        </Card>
      ) : (
        <div className="space-y-3">
          {devices.map((device) => {
            const config = getDeviceConfig(device.deviceId);
            const selectedModel = selectedModels[device.deviceId];
            const model = selectedModel ? DEVICE_MODELS.find((m) => m.name === selectedModel) : null;

            // 🔍 DEBUG: ตรวจสอบข้อมูล device
            console.log('[DEVICE-CONFIG-DEBUG] Device:', device.deviceName);
            console.log('[DEVICE-CONFIG-DEBUG] boardType:', device.boardType);
            console.log('[DEVICE-CONFIG-DEBUG] configurable:', device.configurable);
            console.log('[DEVICE-CONFIG-DEBUG] currentModel:', device.currentModel);
            console.log('[DEVICE-CONFIG-DEBUG] Full device object:', device);

            return (
              <Card key={device.deviceId} className="p-4">
                <div className="flex items-start justify-between gap-4">
                  <div className="flex-1 space-y-3">
                    <div className="flex items-center gap-2">
                      <h3 className="font-medium">{device.deviceName}</h3>
                      <Badge variant={device.online ? "default" : "secondary"}>
                        {device.online ? "Online" : "Offline"}
                      </Badge>
                      {device.boardType && (
                        <Badge variant="outline" className="text-xs bg-blue-50 dark:bg-blue-950">
                          {device.boardType}
                        </Badge>
                      )}
                      {config && (
                        <Badge variant="outline" className="text-xs">
                          {config.device_model}
                        </Badge>
                      )}
                    </div>
                    <p className="text-xs text-muted-foreground">
                      Device ID: {device.deviceId} • MAC: {device.macAddress}
                    </p>

                    {/* 🔍 DEBUG: แสดงข้อมูล Debug (แสดงเสมอ) */}
                    <div className="text-xs bg-yellow-50 dark:bg-yellow-950/30 p-3 rounded border-2 border-yellow-400 dark:border-yellow-600">
                      <p className="font-bold text-yellow-800 dark:text-yellow-300 mb-1">🔍 DEBUG INFO:</p>
                      <div className="font-mono text-[11px] space-y-1">
                        <p>boardType: <span className="font-bold text-red-600">{device.boardType || 'undefined'}</span></p>
                        <p>configurable: <span className="font-bold text-red-600">{device.configurable?.toString() || 'undefined'}</span></p>
                        <p>currentModel: <span className="font-bold text-red-600">{device.currentModel || 'undefined'}</span></p>
                        <p>Check result: boardType === "ESP8266" → <span className="font-bold text-red-600">{(device.boardType === "ESP8266").toString()}</span></p>
                      </div>
                    </div>

                    {/* แสดง warning สำหรับ ESP32 (ไม่ต้อง config) */}
                    {device.boardType === "ESP32" && (
                      <div className="text-xs bg-blue-50 dark:bg-blue-950/30 p-3 rounded border border-blue-200 dark:border-blue-900 space-y-1">
                        <p className="font-semibold text-blue-800 dark:text-blue-300">
                          ℹ️ ESP32 - Blood Pressure Monitor (ไม่ต้องตั้งค่า)
                        </p>
                        <p className="text-muted-foreground">
                          อุปกรณ์นี้ใช้สำหรับวัดความดันโดยเฉพาอันนี้ ใช้ Baud Rate 115200 คงที่ ไม่ต้องตั้งค่า Model
                        </p>
                        <p className="text-xs text-muted-foreground">
                          Current: {device.currentModel} @ {device.currentBaudRate} baud
                        </p>
                      </div>
                    )}

                    {/* Current Device Config - แสดงเฉพาะ ESP8266 */}
                    {device.boardType === "ESP8266" && device.currentModel && (
                      <div className="text-xs bg-blue-50 dark:bg-blue-950/30 p-3 rounded border border-blue-200 dark:border-blue-900 space-y-1">
                        <p className="font-semibold text-blue-800 dark:text-blue-300">
                          🔧 Config ปัจจุบันที่ใช้งาน:
                        </p>
                        <div className="flex items-center gap-2 text-muted-foreground">
                          <span>Model: <span className="font-medium text-foreground">{device.currentModel}</span></span>
                          <span>•</span>
                          <span>Baud: <span className="font-medium text-foreground">{device.currentBaudRate}</span></span>
                        </div>
                        {config && config.device_model !== device.currentModel && (
                          <p className="text-orange-600 dark:text-orange-400 text-xs">
                            ⚠️ Model ที่บันทึกไว้ ({config.device_model}) ไม่ตรงกับที่กำลังใช้
                          </p>
                        )}
                      </div>
                    )}

                    {/* Config section - แสดงเฉพาะ ESP8266 เท่านั้น (แก้ไขได้เสมอ) */}
                    {(() => {
                      console.log('[RENDER-CHECK] Checking condition for device:', device.deviceName);
                      console.log('[RENDER-CHECK] device.boardType === "ESP8266"?', device.boardType === "ESP8266");
                      console.log('[RENDER-CHECK] Will render config section?', device.boardType === "ESP8266");
                      return device.boardType === "ESP8266";
                    })() && (
                      <>
                        <div className="space-y-2">
                          <Label htmlFor={`model-${device.deviceId}`} className="text-xs">
                            เลือก Model ของเครื่อง (สามารถเปลี่ยนได้ตลอดเวลา)
                          </Label>
                          <Select
                            value={selectedModel || ""}
                            onValueChange={(value) => handleModelChange(device.deviceId, value)}
                          >
                            <SelectTrigger id={`model-${device.deviceId}`}>
                              <SelectValue placeholder="-- เลือก Model --" />
                            </SelectTrigger>
                            <SelectContent>
                              {DEVICE_MODELS.map((m) => (
                                <SelectItem key={m.name} value={m.name}>
                                  {m.name} - {m.description}
                                </SelectItem>
                              ))}
                            </SelectContent>
                          </Select>

                          {model && (
                            <div className="text-xs bg-muted/50 p-3 rounded space-y-1.5">
                              <div className="flex items-center gap-2">
                                <span className="font-medium">📡 Baud Rate:</span>
                                <span className="text-muted-foreground">{model.baudRate}</span>
                              </div>
                              <div className="space-y-1">
                                <p className="font-medium">✨ ค่าที่วัดได้:</p>
                                <ul className="ml-4 space-y-0.5 text-muted-foreground">
                                  {model.features.includes("weight") && (
                                    <li>• น้ำหนัก (Weight)</li>
                                  )}
                                  {model.features.includes("height") && (
                                    <li>• ส่วนสูง (Height)</li>
                                  )}
                                  {model.features.includes("blood_pressure") && (
                                    <>
                                      <li>• ความดันโลหิต (Blood Pressure)</li>
                                      <li>• ชีพจร (Pulse)</li>
                                    </>
                                  )}
                                </ul>
                              </div>
                            </div>
                          )}
                        </div>

                        {config && (
                          <div className="text-xs text-muted-foreground">
                            <p>อัพเดทล่าสุด: {new Date(config.updated_at).toLocaleString("th-TH")}</p>
                          </div>
                        )}
                      </>
                    )}
                  </div>

                  {/* Buttons - แสดงเฉพาะ ESP8266 (บันทึกได้เสมอ) */}
                  {device.boardType === "ESP8266" && (
                    <div className="flex flex-col gap-2">
                    <Button
                      size="sm"
                      onClick={() => handleSaveConfig(device)}
                      disabled={!selectedModel || saving === device.deviceId}
                    >
                      {saving === device.deviceId ? (
                        <>
                          <RefreshCw className="mr-2 h-4 w-4 animate-spin" />
                          Saving...
                        </>
                      ) : (
                        <>
                          <Save className="mr-2 h-4 w-4" />
                          Save
                        </>
                      )}
                    </Button>

                    {config && (
                      <Button
                        size="sm"
                        variant="ghost"
                        onClick={() => handleDeleteConfig(device.deviceId)}
                        disabled={deleting === device.deviceId}
                      >
                        {deleting === device.deviceId ? (
                          <>
                            <RefreshCw className="mr-2 h-4 w-4 animate-spin" />
                            Deleting...
                          </>
                        ) : (
                          <>
                            <Trash2 className="mr-2 h-4 w-4" />
                            Delete
                          </>
                        )}
                      </Button>
                    )}
                  </div>
                  )}
                </div>
              </Card>
            );
          })}
        </div>
      )}
    </section>
  );
}
