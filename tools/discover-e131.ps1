param(
  [string[]]$Targets = @(),
  [switch]$Auto,
  # Keep these as untyped/object so argument binder quirks don't hard-fail when
  # users pass mixed CIDR/range targets in a single array.
  [object]$DiscoveryPort = 5569,
  [object]$ListenMs = 1500,
  [object]$MinIntervalMs = 5,
  [object]$MaxHosts = 4096,
  [switch]$DryRun
)

$DISCOVERY_MAGIC = "E131DISC1"
$U32_ALL_ONES = [UInt32]4294967295

function Parse-IntOrDefault {
  param(
    [Parameter(Mandatory=$true)][object]$Value,
    [Parameter(Mandatory=$true)][int]$Default
  )
  try {
    return [int]$Value
  } catch {
    return $Default
  }
}

function LooksLike-Target {
  param([string]$S)
  if ([string]::IsNullOrWhiteSpace($S)) { return $false }
  # CIDR: x.x.x.x/nn
  if ($S -match '^\d{1,3}(\.\d{1,3}){3}/\d{1,2}$') { return $true }
  # Range: x.x.x.x-y.y.y.y
  if ($S -match '^\d{1,3}(\.\d{1,3}){3}-\d{1,3}(\.\d{1,3}){3}$') { return $true }
  # Plain IPv4
  if ($S -match '^\d{1,3}(\.\d{1,3}){3}$') { return $true }
  return $false
}

$DiscoveryPortInt = Parse-IntOrDefault -Value $DiscoveryPort -Default 5569
$ListenMsInt = Parse-IntOrDefault -Value $ListenMs -Default 1500
$MinIntervalMsInt = Parse-IntOrDefault -Value $MinIntervalMs -Default 5
$MaxHostsInt = Parse-IntOrDefault -Value $MaxHosts -Default 4096

# If PowerShell argument binding accidentally shoved a target into -DiscoveryPort,
# recover it and revert to defaults for the port.
if (-not ($DiscoveryPort -is [int]) -and (LooksLike-Target -S ([string]$DiscoveryPort))) {
  if ($Targets.Count -eq 0 -or -not ($Targets -contains ([string]$DiscoveryPort))) {
    $Targets = @($Targets) + @([string]$DiscoveryPort)
  }
  $DiscoveryPortInt = 5569
}

function Get-IPv4FromString {
  param([string]$Ip)
  try {
    return [System.Net.IPAddress]::Parse($Ip)
  } catch {
    return $null
  }
}

function Convert-IpToUInt32 {
  param([System.Net.IPAddress]$Ip)
  $bytes = $Ip.GetAddressBytes()
  # Network order is big-endian.
  # Avoid shift/or operators (they behave as signed int shifts in PS),
  # use UInt64 math to stay correct for values > Int32.MaxValue.
  return [UInt32](
    ([UInt64]$bytes[0] * 16777216) +  # 256^3
    ([UInt64]$bytes[1] * 65536) +     # 256^2
    ([UInt64]$bytes[2] * 256) +       # 256^1
    ([UInt64]$bytes[3])               # 256^0
  )
}

function Convert-UInt32ToIp {
  param([UInt32]$Value)
  # BitConverter is reliable across signed/unsigned edge cases.
  # .NET returns little-endian bytes on Windows, so reorder to network order (big-endian).
  $le = [BitConverter]::GetBytes([UInt32]$Value)
  return [System.Net.IPAddress]::new([byte[]]@($le[3], $le[2], $le[1], $le[0]))
}

function Get-NetTargetsFromCIDR {
  param([string]$Cidr)

  # Supports x.x.x.x/nn
  $parts = $Cidr.Split('/')
  if ($parts.Length -ne 2) { return @() }

  $ip = Get-IPv4FromString $parts[0]
  if (-not $ip) { return @() }

  $prefixLen = [int]$parts[1]
  if ($prefixLen -lt 0 -or $prefixLen -gt 32) { return @() }

  $ipU = Convert-IpToUInt32 $ip
  $shift = [int](32 - $prefixLen)
  if ($shift -lt 0) { return @() }

  $mask = if ($prefixLen -eq 0) {
    [UInt32]0
  } else {
    # Left shift expects a non-negative shift count.
    $U32_ALL_ONES -shl $shift
  }
  $netU = $ipU -band $mask

  # Default host count; may be overridden by /24 clamp below.
  $hostCount = if ($prefixLen -eq 32) { 1 } else { [int](1 -shl $shift) }

  # To avoid accidentally scanning huge networks, clamp at /24.
  # If CIDR is larger than /24, only scan the first /24 block.
  if ($prefixLen -lt 24) {
    $clampedPrefix = 24
    $mask24 = $U32_ALL_ONES -shl [int](32 - $clampedPrefix)
    $netU = $ipU -band $mask24
    $hostCount = 256
  }

  $targets = New-Object System.Collections.Generic.List[string]
  for ($i = 0; $i -lt $hostCount; $i++) {
    $addr = Convert-UInt32ToIp ([UInt32]($netU + [UInt32]$i))
    $targets.Add($addr.ToString()) | Out-Null
  }

  return $targets
}

function Get-NetTargetsFromRange {
  param([string]$Range)

  # Supports x.x.x.x-y.y.y.y
  $parts = $Range.Split('-')
  if ($parts.Length -ne 2) { return @() }

  $startIp = Get-IPv4FromString $parts[0]
  $endIp = Get-IPv4FromString $parts[1]
  if (-not $startIp -or -not $endIp) { return @() }

  $a = Convert-IpToUInt32 $startIp
  $b = Convert-IpToUInt32 $endIp
  if ($b -lt $a) { $tmp = $a; $a = $b; $b = $tmp }

  $count = [int]($b - $a + 1)
  if ($count -gt $MaxHostsInt) { $count = $MaxHostsInt }

  $targets = New-Object System.Collections.Generic.List[string]
  for ($i = 0; $i -lt $count; $i++) {
    $addr = Convert-UInt32ToIp ([UInt32]($a + [UInt32]$i))
    $targets.Add($addr.ToString()) | Out-Null
  }
  return $targets
}

function Get-AutoTargets {
  # Best-effort: use directly-connected interface prefixes from Windows.
  # Then clamp anything larger than /24 down to the first /24 block.
  # PrefixOrigin enumerator values differ across Windows/PowerShell versions,
  # so avoid hard-coding 'Connected'. Instead, query all IPv4 addresses and
  # keep likely interface addresses.
  $ifAddrs = Get-NetIPAddress -AddressFamily IPv4 -ErrorAction SilentlyContinue |
    Where-Object {
      $_.IPAddress -notlike "169.254.*" -and $_.IPAddress -ne "0.0.0.0" -and
      $_.PrefixLength -ge 0 -and $_.PrefixLength -le 32 -and
      $_.AddressState -eq "Preferred"
    }

  $targets = New-Object System.Collections.Generic.List[string]
  foreach ($ni in $ifAddrs) {
    $prefixLen = [int]$ni.PrefixLength
    $cidr = "$($ni.IPAddress)/$prefixLen"
    $cidrTargets = Get-NetTargetsFromCIDR -Cidr $cidr
    foreach ($t in $cidrTargets) {
      if ($targets.Count -ge $MaxHostsInt) { break }
      $targets.Add($t) | Out-Null
    }
    if ($targets.Count -ge $MaxHostsInt) { break }
  }

  return $targets
}

if (-not $Auto -and $Targets.Count -eq 0) {
  Write-Host "Usage: .\discover-e131.ps1 -Targets @('192.168.1.0/24','10.20.30.10-10.20.30.100')"
  Write-Host "   or: .\discover-e131.ps1 -Auto"
  exit 1
}

$targetList = New-Object System.Collections.Generic.List[string]

if ($Auto) {
  $targetList = Get-AutoTargets
} else {
  foreach ($t in $Targets) {
    if ($targetList.Count -ge $MaxHostsInt) { break }
    if ($t -match '/') {
      foreach ($addr in (Get-NetTargetsFromCIDR -Cidr $t)) {
        if ($targetList.Count -ge $MaxHostsInt) { break }
        $targetList.Add($addr) | Out-Null
      }
    } elseif ($t -match '-') {
      foreach ($addr in (Get-NetTargetsFromRange -Range $t)) {
        if ($targetList.Count -ge $MaxHostsInt) { break }
        $targetList.Add($addr) | Out-Null
      }
    } else {
      $ip = Get-IPv4FromString $t
      if ($ip) {
        if ($targetList.Count -lt $MaxHostsInt) {
          $targetList.Add($ip.ToString()) | Out-Null
        }
      }
    }
  }
}

$targetList = $targetList | Select-Object -Unique
if ($targetList.Count -gt $MaxHostsInt) {
  $targetList = $targetList.GetRange(0, $MaxHostsInt)
}

if ($DryRun) {
  Write-Host "Expanded $($targetList.Count) targets:"
  $targetList | Sort-Object | ForEach-Object { Write-Host $_ }
  exit 0
}

$rng = [System.Security.Cryptography.RandomNumberGenerator]::Create()
$bytes = New-Object byte[] 8
$rng.GetBytes($bytes)
[UInt64]$reqId = [BitConverter]::ToUInt64($bytes, 0)
$reqIdHex = ("{0:x16}" -f $reqId)

$payload = "$DISCOVERY_MAGIC|reqId=$reqIdHex"
$payloadBytes = [System.Text.Encoding]::ASCII.GetBytes($payload)

$udp = New-Object System.Net.Sockets.UdpClient 0

$resultsByMac = @{}

function Process-AvailableResponses {
  param(
    [Parameter(Mandatory=$true)][string]$ReqIdHex,
    [Parameter(Mandatory=$true)][System.Net.Sockets.UdpClient]$Udp
  )

  while ($Udp.Available -gt 0) {
    try {
      $remoteEP = New-Object System.Net.IPEndPoint([System.Net.IPAddress]::Any, 0)
      $bytes = $Udp.Receive([ref]$remoteEP)
      $txt = [System.Text.Encoding]::ASCII.GetString($bytes)

      if (-not ($txt -like "$DISCOVERY_MAGIC*")) { continue }

      # Parse key/value fields.
      $parts = $txt.Split('|')
      if ($parts.Length -lt 2) { continue }

      $kv = @{}
      foreach ($p in $parts) {
        if ($p -match '=') {
          $k, $v = $p.Split('=', 2)
          $kv[$k] = $v
        }
      }

      if ($kv['reqId'] -ne $ReqIdHex) { continue }
      $mac = $kv['mac']
      if ([string]::IsNullOrWhiteSpace($mac)) { continue }

      $resultsByMac[$mac] = [pscustomobject]@{
        mac = $mac
        ip = $kv['ip']
        hostname = $kv['hostname']
        dhcp = $kv['dhcp']
        receivedFrom = $remoteEP.Address.ToString()
      }
    } catch {
      # Ignore individual receive/parse errors
    }
  }
}

Write-Host "Sending discovery to $($targetList.Count) targets on UDP $DiscoveryPortInt..."

$lastSend = Get-Date
foreach ($ipStr in $targetList) {
  # Rate limit sends slightly.
  $now = Get-Date
  $elapsedMs = ($now - $lastSend).TotalMilliseconds
  if ($elapsedMs -lt $MinIntervalMsInt) {
    Start-Sleep -Milliseconds ($MinIntervalMsInt - $elapsedMs)
  }
  $lastSend = Get-Date

  try {
    [void]$udp.Send($payloadBytes, $payloadBytes.Length, $ipStr, $DiscoveryPortInt)
  } catch {
    # Ignore individual send failures (firewalled/route unreachable IPs)
  }

  # Read any replies that arrived while we were still sending requests.
  Process-AvailableResponses -ReqIdHex $reqIdHex -Udp $udp
}

$deadline = (Get-Date).AddMilliseconds($ListenMsInt)
while ((Get-Date) -lt $deadline) {
  try {
    if ($udp.Available -le 0) {
      Start-Sleep -Milliseconds 20
      continue
    }
    Process-AvailableResponses -ReqIdHex $reqIdHex -Udp $udp
  } catch {
    # Ignore receive errors/timeouts
  }
}

$udp.Close()

if ($resultsByMac.Count -eq 0) {
  Write-Host "No devices responded."
  exit 0
}

$results = $resultsByMac.Values | Sort-Object ip
$results | Format-Table mac, ip, hostname, dhcp, receivedFrom -AutoSize

