import { Card, CardContent, CardDescription, CardHeader, CardTitle } from "@/components/ui/card";

type ActiveSessionCardProps = {
  session?: {
    idcard?: string | null;
    pid?: string | number | null;
    visitno?: string | number | null;
    pcucode?: string | null;
    last_update?: string | null;
    weight?: string | number | null;
    height?: string | number | null;
    pressure?: string | null;
    pressure2?: string | null;
    temperature?: string | number | null;
    pulse?: string | number | null;
  } | null;
};

export function ActiveSessionCard({ session }: ActiveSessionCardProps) {
  const formatLocalDateTime = (value?: string | null) => {
    if (!value) {
      return "--";
    }

    // SQLite timestamps are stored without timezone; treat them as UTC and render in machine local time.
    const asIsoUtc = value.includes("T") ? `${value.endsWith("Z") ? value : `${value}Z`}` : `${value.replace(" ", "T")}Z`;
    const parsed = new Date(asIsoUtc);
    if (Number.isNaN(parsed.getTime())) {
      return value;
    }

    return new Intl.DateTimeFormat(undefined, {
      year: "numeric",
      month: "2-digit",
      day: "2-digit",
      hour: "2-digit",
      minute: "2-digit",
      second: "2-digit",
      hour12: false
    }).format(parsed);
  };

  const formatBP = (pressure?: string | null, pressure2?: string | null) => {
    if (pressure && pressure2) {
      return `${pressure}/${pressure2}`;
    }
    if (pressure) {
      return pressure;
    }
    if (pressure2) {
      return pressure2;
    }
    return "--";
  };

  // ตรวจสอบว่าเป็น temporary session (ไม่มี ID Card) หรือไม่
  const isTempSession = !session?.idcard || session.idcard === "" || session.idcard === "--";
  const hasVitals = Boolean(
    session?.weight || 
    session?.height || 
    session?.pressure || 
    session?.temperature || 
    session?.pulse
  );

  return (
    <Card className={isTempSession && hasVitals ? "border-orange-400 bg-orange-50 dark:bg-orange-950" : ""}>
      <CardHeader>
        <CardTitle className="text-base">Active Session</CardTitle>
        <CardDescription>
          {isTempSession && hasVitals 
            ? "⚠️ มีข้อมูลแล้ว - กรุณาสแกนบัตรประชาชน" 
            : "Latest incoming vitals"
          }
        </CardDescription>
      </CardHeader>
      <CardContent className="grid gap-3 text-sm">
        {/* แสดง warning ถ้ามีข้อมูลแต่ไม่มีบัตร */}
        {isTempSession && hasVitals && (
          <div className="mb-2 p-3 bg-orange-100 dark:bg-orange-900/30 border border-orange-300 dark:border-orange-700 rounded-md">
            <p className="text-sm font-semibold text-orange-800 dark:text-orange-300 mb-1">
              📢 รอสแกนบัตรประชาชน
            </p>
            <p className="text-xs text-orange-700 dark:text-orange-400">
              ข้อมูลจะแสดงบนหน้าจอชั่วคราว แต่จะ<span className="font-bold">ไม่บันทึกลงระบบ</span>จนกว่าจะสแกนบัตร
            </p>
          </div>
        )}
        
        <div className="flex items-center justify-between">
          <span className="text-muted-foreground">ID Card</span>
          <span className={`font-medium ${isTempSession ? "text-orange-600 dark:text-orange-400 font-bold" : ""}`}>
            {isTempSession ? "⚠️ รอสแกนบัตร" : session.idcard}
          </span>
        </div>
        <div className="flex items-center justify-between">
          <span className="text-muted-foreground">PID</span>
          <span className="font-medium">{session?.pid ?? "--"}</span>
        </div>
        <div className="flex items-center justify-between">
          <span className="text-muted-foreground">Visit No</span>
          <span className="font-medium">{session?.visitno ?? "--"}</span>
        </div>
        <div className="flex items-center justify-between">
          <span className="text-muted-foreground">Last Update</span>
          <span className="font-medium">{formatLocalDateTime(session?.last_update)}</span>
        </div>
        <div className="flex items-center justify-between">
          <span className="text-muted-foreground">Weight</span>
          <span className={`font-medium ${session?.weight ? 'text-green-600 dark:text-green-400 font-bold' : ''}`}>
            {session?.weight ?? "--"}
          </span>
        </div>
        <div className="flex items-center justify-between">
          <span className="text-muted-foreground">Height</span>
          <span className={`font-medium ${session?.height ? 'text-green-600 dark:text-green-400 font-bold' : ''}`}>
            {session?.height ?? "--"}
          </span>
        </div>
        <div className="flex items-center justify-between">
          <span className="text-muted-foreground">BP</span>
          <span className={`font-medium ${(session?.pressure || session?.pressure2) ? 'text-green-600 dark:text-green-400 font-bold' : ''}`}>
            {formatBP(session?.pressure, session?.pressure2)}
          </span>
        </div>
        <div className="flex items-center justify-between">
          <span className="text-muted-foreground">Temperature</span>
          <span className={`font-medium ${session?.temperature ? 'text-green-600 dark:text-green-400 font-bold' : ''}`}>
            {session?.temperature ?? "--"}
          </span>
        </div>
        <div className="flex items-center justify-between">
          <span className="text-muted-foreground">Pulse</span>
          <span className={`font-medium ${session?.pulse ? 'text-green-600 dark:text-green-400 font-bold' : ''}`}>
            {session?.pulse ?? "--"}
          </span>
        </div>
      </CardContent>
    </Card>
  );
}
